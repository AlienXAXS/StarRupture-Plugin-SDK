// Tests for the v85 settings members of plugin_interface.h. One file, three
// configurations of PluginSettingsTests.vcxproj:
//
//   Release   the default need, no optional level: the v85 members and their
//             accessors are not there.
//   Optional  the default need with PLUGIN_OPTIONAL_INTERFACE=85: the members
//             are hidden and only the PluginOpt accessors reach them. The
//             loader is faked with zeroed tables, each v85 slot written at its
//             frozen offset.
//   Need85    PLUGIN_NEEDS_INTERFACE=85: the members are there.
#include <plugin_interface.h>

#include <cstdio>
#include <cstring>

static int g_checks = 0;
static int g_failed = 0;

static void Check(bool ok, const char* what)
{
	++g_checks;
	if (!ok)
	{
		++g_failed;
		printf("    FAIL %s\n", what);
	}
}

namespace
{
	template <class Hooks>
	concept HasConfigAdmin = requires(Hooks* hooks) { hooks->ConfigAdmin; };

	template <class Config>
	concept HasOnChanged = requires(Config* config) { config->RegisterOnChanged; };

	template <class Config>
	concept HasOffChanged = requires(Config* config) { config->UnregisterOnChanged; };

	static_assert(HasConfigAdmin<IPluginHooks> == (PLUGIN_NEEDS_INTERFACE >= 85),
		"ConfigAdmin is hidden below interface 85");
	static_assert(HasOnChanged<IPluginConfig> == (PLUGIN_NEEDS_INTERFACE >= 85),
		"RegisterOnChanged is hidden below interface 85");
	static_assert(HasOffChanged<IPluginConfig> == (PLUGIN_NEEDS_INTERFACE >= 85),
		"UnregisterOnChanged is hidden below interface 85");
	static_assert(PLUGIN_INTERFACE_VERSION == 85 && PLUGIN_INTERFACE_VERSION_MAX == 85,
		"this SDK is interface 85");

	// The values a plugin compiles in.
	static_assert(PLUGIN_CONFIG_SET_CHECK_ONLY == 0x1u, "check-only flag");
	static_assert(PLUGIN_CONFIG_ADMIN_NOT_READY    == -1, "not ready");
	static_assert(PLUGIN_CONFIG_ADMIN_NO_PLUGIN    == -2, "no plugin");
	static_assert(PLUGIN_CONFIG_ADMIN_NO_SETTING   == -3, "no setting");
	static_assert(PLUGIN_CONFIG_ADMIN_BAD_VALUE    == -4, "bad value");
	static_assert(PLUGIN_CONFIG_ADMIN_REFUSED      == -5, "refused");
	static_assert(PLUGIN_CONFIG_ADMIN_WRITE_FAILED == -6, "write failed");
	static_assert(PLUGIN_CONFIG_ADMIN_WRONG_THREAD == -7, "wrong thread");
	static_assert(PLUGIN_CONFIG_ADMIN_BUSY         == -8, "busy");
}

#if PLUGIN_OPTIONAL_INTERFACE > PLUGIN_NEEDS_INTERFACE
PLUGIN_EXPORT_HOST_INFO()
#endif

#if PLUGIN_OPTIONAL_INTERFACE >= 85

namespace
{
	int g_registered = 0, g_unregistered = 0;

	void FakeRegister(const IPluginSelf*, PluginConfigChangedCallback) { ++g_registered; }
	void FakeUnregister(const IPluginSelf*, PluginConfigChangedCallback) { ++g_unregistered; }
	void OnChanged(const char*, const char*, const char*) {}

#if PLUGIN_NEEDS_INTERFACE < 85
	void Report(uint32_t level)
	{
		const PluginHostInfo host{ sizeof(PluginHostInfo), level };
		PluginSetHostInfo(&host);
	}
#endif
}

#endif

int main()
{
	printf("plugin settings (need %d, optional %d)\n", PLUGIN_NEEDS_INTERFACE, PLUGIN_OPTIONAL_INTERFACE);

#if PLUGIN_OPTIONAL_INTERFACE >= 85
	// The tables the loader hands out. A build below need 85 sees shorter ones,
	// so the v85 slots are written by offset.
	alignas(IPluginHooks) unsigned char hooksBlock[256] = {};
	alignas(IPluginConfig) unsigned char configBlock[256] = {};
	const IPluginHooks*  hooks  = reinterpret_cast<const IPluginHooks*>(hooksBlock);
	const IPluginConfig* config = reinterpret_cast<const IPluginConfig*>(configBlock);

	IPluginConfigAdmin admin{};
	IPluginConfigAdmin* adminSlot = &admin;
	PluginConfigOnChangedFunc onSlot = &FakeRegister;
	PluginConfigOnChangedFunc offSlot = &FakeUnregister;
	memcpy(hooksBlock + 216, &adminSlot, sizeof(adminSlot));
	memcpy(configBlock + 80, &onSlot, sizeof(onSlot));
	memcpy(configBlock + 88, &offSlot, sizeof(offSlot));

#if PLUGIN_NEEDS_INTERFACE >= 85
	// A loader that loaded this plugin has 85, whether or not it has reported.
	Check(hooks->ConfigAdmin == &admin, "the ConfigAdmin member is the slot at 216");
	Check(config->RegisterOnChanged == &FakeRegister, "the RegisterOnChanged member is the slot at 80");
	Check(config->UnregisterOnChanged == &FakeUnregister, "the UnregisterOnChanged member is the slot at 88");
#else
	Check(!PluginHostHas(85), "before the loader reports, level 85 is not known");
	Check(PluginOptConfigAdmin(hooks) == nullptr, "before the report, PluginOptConfigAdmin is null");
	Check(PluginOptConfigOnChanged(config) == nullptr, "before the report, PluginOptConfigOnChanged is null");
	Check(PluginOptConfigOffChanged(config) == nullptr, "before the report, PluginOptConfigOffChanged is null");

	Report(84);
	Check(PluginHostHas(84) && !PluginHostHas(85), "a loader reporting 84 does not have 85");
	Check(PluginOptConfigAdmin(hooks) == nullptr, "on an 84 loader, PluginOptConfigAdmin is null");
	Check(PluginOptConfigOnChanged(config) == nullptr, "on an 84 loader, PluginOptConfigOnChanged is null");
	Check(PluginOptConfigOffChanged(config) == nullptr, "on an 84 loader, PluginOptConfigOffChanged is null");

	Report(85);
	Check(PluginHostHas(85), "after the report, level 85 is known");
#endif

	Check(PluginOptConfigAdmin(hooks) == &admin, "PluginOptConfigAdmin finds the table");
	Check(PluginOptConfigOnChanged(config) == &FakeRegister, "PluginOptConfigOnChanged finds RegisterOnChanged");
	Check(PluginOptConfigOffChanged(config) == &FakeUnregister, "PluginOptConfigOffChanged finds UnregisterOnChanged");

	Check(PluginOptConfigAdmin(nullptr) == nullptr, "null hooks give no table");
	Check(PluginOptConfigOnChanged(nullptr) == nullptr, "a null config gives no register function");
	Check(PluginOptConfigOffChanged(nullptr) == nullptr, "a null config gives no unregister function");

	if (PluginConfigOnChangedFunc on = PluginOptConfigOnChanged(config))
		on(nullptr, &OnChanged);
	Check(g_registered == 1 && g_unregistered == 0, "the register accessor calls only RegisterOnChanged");
	if (PluginConfigOnChangedFunc off = PluginOptConfigOffChanged(config))
		off(nullptr, &OnChanged);
	Check(g_registered == 1 && g_unregistered == 1, "the unregister accessor calls only UnregisterOnChanged");
#else
	Check(!PluginHostHas(85), "at the default need, level 85 is not assumed");
#endif

	printf("%d checks, %d failed\n", g_checks, g_failed);
	return g_failed ? 1 : 0;
}
