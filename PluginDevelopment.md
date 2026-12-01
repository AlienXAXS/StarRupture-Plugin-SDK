# Plugin Development Guide -- StarRupture ModLoader

> End-user documentation is in [README.md](README.md) and [How To Use](How%20To%20Use.md).

> **Building a plugin?** Use the [StarRupture-Plugin-SDK](https://github.com/AlienXAXS/StarRupture-Plugin-SDK) repo — it contains the headers, UE5 SDK, ExamplePlugin template, and pre-built `dwmapi.dll` releases. You do **not** need to fork or build the modloader itself.

This guide covers building the mod loader from source, creating new plugins, the full plugin API, and the interface version changelog.

---

## Table of Contents

1. [Building from Source](#building-from-source)
2. [Project Structure](#project-structure)
3. [Creating a Plugin](#creating-a-plugin)
4. [Plugin Lifecycle](#plugin-lifecycle)
5. [Plugin Manifest & Auto-Update](#plugin-manifest--auto-update)
6. [API Reference](#api-reference)
   - [IPluginSelf](#ipluginself)
   - [IPluginLogger](#ipluginlogger)
   - [IPluginConfig](#ipluginconfig)
   - [Pattern Scanning -- OnPluginLoadHooks / IPluginHookScanner](#pattern-scanning----onpluginloadhooks--ipluginhookscanner)
     - [v68: a pattern must be unique, and it must be what you said it is](#v68-a-pattern-must-be-unique-and-it-must-be-what-you-said-it-is)
   - [IPluginHooks -- Sub-Interfaces](#ipluginhooks----sub-interfaces)
     - [hooks->Engine (IPluginEngineEvents)](#hooks-engine)
     - [hooks->World (IPluginWorldEvents)](#hooks-world)
     - [hooks->Players (IPluginPlayerEvents)](#hooks-players)
     - [hooks->Actors (IPluginActorEvents)](#hooks-actors)
     - [hooks->Spawner (IPluginSpawnerHooks)](#hooks-spawner)
     - [hooks->Hooks (IPluginHookUtils)](#hooks-hooks)
     - [hooks->Memory (IPluginMemoryUtils)](#hooks-memory)
     - [hooks->Input (IPluginInputEvents) -- Client only](#hooks-input)
     - [hooks->UI (IPluginUIEvents) -- Client only](#hooks-ui)
     - [hooks->HUD (IPluginHUDEvents) -- Client only](#hooks-hud)
     - [hooks->HUD->DebugDraw (IPluginDebugDraw) -- Client only](#hooks-hud-debugdraw)
     - [hooks->Network (IPluginNetworkChannel) -- Server + Client](#hooks-network)
     - [hooks->NativePointers (IPluginNativePointers)](#hooks-nativepointers)
     - [hooks->Text (IPluginTextUtils)](#hooks-text)
     - [hooks->NetMode (IPluginNetModeInfo) -- Server + Client](#hooks-netmode)
     - [hooks->ImGuiTextures (IPluginImGuiTextures) -- Client only](#hooks-imguitextures)
       - [Item icons (item_icons.h)](#item-icons-item_iconsh)
       - [Drawing library images (plugin_images.h)](#drawing-library-images-plugin_imagesh)
     - [hooks->Splash (IPluginSplash) -- Client only](#hooks-splash)
     - [hooks->HttpServer (IPluginHttpServer) -- Server only](#hooks-httpserver)
     - [hooks->Crafting (IPluginCraftingEvents)](#hooks-crafting)
     - [hooks->ObjectWalker (IPluginObjectWalker)](#hooks-objectwalker)
     - [hooks->Delegate (IPluginDelegateHook)](#hooks-delegate)
     - [hooks->ObjectProperties (IPluginObjectProperties)](#hooks-objectproperties)
     - [hooks->Console (IPluginConsole)](#hooks-console)
     - [hooks->GameMenu (IPluginGameMenu) -- Client only](#hooks-gamemenu)
     - [hooks->Pak (IPluginPak)](#hooks-pak)
7. [Interface Version Changelog](#interface-version-changelog)
8. [Troubleshooting](#troubleshooting)

---

## Building from Source

### Prerequisites

- Visual Studio 2022 with the C++ desktop workload (C++20 required)
- Windows SDK 10.0+
- A copy of the StarRupture Unreal Engine SDK (Dumper-7 generated) placed at `StarRupture SDK/`

### Build Configurations

The solution provides six configurations (all x64):

| Configuration    | Output DLL       | SDK path                         | Defines                      |
|------------------|------------------|----------------------------------|------------------------------|
| Debug            | dwmapi.dll       | StarRupture SDK/SDK/             | (none)                       |
| Release          | dwmapi.dll       | StarRupture SDK/SDK/             | (none)                       |
| Client Debug     | dwmapi.dll       | StarRupture SDK/SDK/             | MODLOADER_CLIENT_BUILD       |
| Client Release   | dwmapi.dll       | StarRupture SDK/SDK/             | MODLOADER_CLIENT_BUILD       |
| Server Debug     | dwmapi.dll       | StarRupture SDK/Server/SDK/      | MODLOADER_SERVER_BUILD       |
| Server Release   | dwmapi.dll       | StarRupture SDK/Server/SDK/      | MODLOADER_SERVER_BUILD       |

- **Client builds** include the full client SDK and enable client-only hooks (Input, UI, HUD).
- **Server builds** use the server-only SDK and disable all client-only hooks (Input, UI, HUD are nullptr).
- **Generic builds** (Debug/Release) use the common SDK subset and also disable client-only hooks.

### Steps

1. Clone the repository.
2. Place the Dumper-7 generated SDK under `StarRupture SDK/`.
3. Open `StarRupture-ModLoader.sln`.
4. Select the desired configuration (Client/Server/Generic x Debug/Release).
5. Build the solution. Output DLLs are placed in `build/[Configuration]/`.

---

## Project Structure

```
StarRupture-ModLoader/
+-- Version_Mod_Loader/          # Core mod loader (ships as dwmapi.dll)
|   +-- logging/logger.cpp       # Multi-level logging system
|   +-- memory_scanner/scanner.cpp  # IDA-style pattern scanning engine
|   +-- hooks/hooks_interface.cpp   # Sub-interface wiring (g_pluginHooks)
|   +-- config/config_manager.cpp   # INI config with schema validation
|   +-- plugins/plugin_manager.cpp  # Plugin discovery and lifecycle
|   +-- plugins/plugin_interface.h  # Plugin API header (copy this into your plugin)
|   +-- hooks/game/               # Game-specific hook groups
|       +-- scan_patterns.h       # Central IDA-pattern registry (all builds)
|       +-- engine_init/          # UGameEngine::Init callback
|       +-- engine_shutdown/      # Engine shutdown callback
|       +-- engine_tick/          # UGameEngine::Tick per-frame callback
|       +-- world_begin_play/     # UWorld::BeginPlay callback
|       +-- any_world_begin_play/ # Any world BeginPlay (with name) callback
|       +-- experience_load/      # UCrExperienceManagerComponent::OnExperienceLoadComplete
|       +-- save_loaded/          # UCrMassSaveSubsystem::OnSaveLoaded
|       +-- actor_begin_play/     # AActor::BeginPlay callback
|       +-- player_joined/        # ACrGameModeBase::PostLogin callback
|       +-- player_left/          # ACrGameModeBase::Logout callback
|       +-- spawner_hooks/        # ActivateSpawner/DeactivateSpawner/DoSpawning Before+After
|       +-- input_hooks/          # UE key input (client only)
|       +-- hud_post_render/      # AHUD::PostRender (client only)
|   +-- UI/imgui_backend.cpp      # DX12 ImGui overlay (client only)
|
+-- StarRupture SDK/              # Dumper-7 generated Unreal Engine SDK
|
+-- ExamplePlugin/                # Starter template for new plugins
+-- KeepTicking_Plugin/           # Anti-AFK keep-alive for servers
+-- RailJunctionFixer/            # Runtime UStruct inheritance patcher
+-- ServerUtility/                # RCON, Steam Query, and CLI settings
+-- Compass_Plugin/               # Minimap compass overlay (client)
```

---

## Creating a Plugin

Use `ExamplePlugin` as your starting point. It is a minimal, working plugin that demonstrates the required structure without modifying gameplay.

### Where the SDKs live

A plugin repo finds the Plugin SDK next to it, so there is nothing to configure. Put both folders in the same parent:

```
AnyFolder\
  StarRupture-Plugin-SDK\      (git clone --recursive)
  StarRupture-Plugin-<Name>\
```

`--recursive` also fetches the Game-SDK headers (`StarRupture SDK`) that live inside the Plugin SDK. A plugin that has its own `StarRupture SDK` submodule uses that one instead. The reusable release workflow (`plugin-release.yml`) takes the Plugin SDK from its own commit (the tag in `uses:`) unless you set `sdk_ref`, and uses the Game-SDK commit that checkout pins (see [Your game build](#your-game-build-plugin_game_built_cl)). To point the build somewhere else, pass the paths on the command line; they win over the defaults:

```
msbuild /p:Configuration="Client Release" /p:Platform=x64 ^
  /p:PluginSDKInclude=D:\sdk\StarRupture-Plugin-SDK\include ^
  /p:GameSDKRoot="D:\sdk\StarRupture-Plugin-SDK\StarRupture SDK"
```

### Quick Start

1. **Copy** the `ExamplePlugin` folder and rename it (e.g. `MyPlugin`).
2. **Rename** `ExamplePlugin.vcxproj` to `MyPlugin.vcxproj`.
3. **Edit** the `.vcxproj` and replace the `<ProjectGuid>` value with a new GUID.
4. **Update** `s_pluginInfo` in `plugin.cpp` with your plugin's name, version, author, description, and `pluginTarget` (`PLUGIN_TARGET_CLIENT` or `PLUGIN_TARGET_SERVER`, required since v33 -- the loader rejects plugins whose target doesn't match the current build).
5. **Add** the project to the solution: right-click solution > Add > Existing Project.
6. **Build** -- the DLL is placed in `bin\x64\[Configuration]\plugins\`.
7. **Install** -- copy the DLL to `<game_dir>\Plugins\`.

### Minimal Plugin (plugin.cpp)

```cpp
#include "plugin.h"
#include "plugin_helpers.h"

static IPluginSelf* g_self = nullptr;

IPluginSelf* GetSelf() { return g_self; }

static PluginInfo s_pluginInfo = {
    "MyPlugin",
    "1.0.0",
    "Your Name",
    "What this plugin does",
    PLUGIN_DECLARED_INTERFACE,
    PLUGIN_TARGET_SERVER  // or PLUGIN_TARGET_CLIENT -- required since v33
};

extern "C" {

__declspec(dllexport) PluginInfo* GetPluginInfo()
{
    return &s_pluginInfo;
}

__declspec(dllexport) bool PluginInit(IPluginSelf* self)
{
    g_self = self; // pointer is stable for the plugin's lifetime

    LOG_INFO("Plugin initializing...");
    // Register callbacks, install hooks, etc.
    return true;
}

__declspec(dllexport) void PluginShutdown()
{
    LOG_INFO("Plugin shutting down...");
    // Unregister callbacks, remove hooks, free resources.
    g_self = nullptr;
}

} // extern "C"
```

### Config System (plugin_config.h pattern)

The config schema system auto-generates an INI file with defaults on first load:

```cpp
// plugin_config.h
static const ConfigEntry CONFIG_ENTRIES[] = {
    { "General", "Enabled",      ConfigValueType::Boolean, "true",  "Enable the plugin" },
    { "General", "PlayerName",   ConfigValueType::String,  "Alice", "Display name"      },
    { "Settings","RefreshRate",  ConfigValueType::Integer, "60",    "Ticks per second"  },
    { "Settings","ScaleFactor",  ConfigValueType::Float,   "1.0",   "UI scale"          },
};
static const ConfigSchema SCHEMA = { CONFIG_ENTRIES, 4 };
```

In `PluginInit`, call `self->config->InitializeFromSchema(self, &SCHEMA)`. The loader creates `Plugins/config/MyPlugin.ini` with all defaults if it does not yet exist.

Read values with type-safe helpers:

```cpp
bool    enabled = self->config->ReadBool  (self, "General",  "Enabled",     true);
int     rate    = self->config->ReadInt   (self, "Settings", "RefreshRate",  60);
float   scale   = self->config->ReadFloat (self, "Settings", "ScaleFactor",  1.0f);
char    name[64];
self->config->ReadString(self, "General", "PlayerName", name, sizeof(name), "Alice");
```

Two more types (interface v71) change how the loader's Config tab draws an entry:

```cpp
    // A dropdown. The description comes first, then each choice after a '|'.
    { "Map", "Style",   ConfigValueType::Choice, "Dark", "Map colours|Dark|Light|Satellite" },
    // No field on the page: the plugin writes it when the player drags the window.
    { "Map", "WindowX", ConfigValueType::Hidden, "-1",   "Window position; -1 centres it"   },
```

- **Choice** stores the choice as written; spaces around each `|` are ignored. The page matches a stored value ignoring case and shows one that is none of the choices as the default, so read it the same way.
- **Hidden** is state the plugin saves by itself. Each section holding any ends with a **Saved state** row whose **Clear** button sets them back to their defaults, calling the plugin's config-change callback for each value it changes. A number counts as its default when it has the same value, so `WriteFloat`'s `-1.000000` matches a default of `"-1"`. Listen for those keys if the plugin keeps the values in memory.

A v70 loader refuses a v71 plugin. A v71 loader built before these two types were added draws a Choice as a text field, with the choices left in its description, and a Hidden entry as a text field; the values still read and write as text.

---

## Plugin Lifecycle

```
Mod loader scans Plugins/ directory
    --> loads MyPlugin.dll
    --> calls GetPluginInfo()    -- reads name, version, interfaceVersion
    --> version check: the declared level must not be above the loader's own maximum
    --> calls PluginSetHostInfo(info)   -- OPTIONAL export (v80, PLUGIN_EXPORT_HOST_INFO()):
                                           the loader's own interface level, for the PluginOpt accessors
    --> calls OnPluginLoadHooks(self, scanner)   -- OPTIONAL export, the only place a
                                                   plugin may pattern scan (v62+).
        -- resolve every AOB you depend on
        -- a miss refuses the plugin unless its key belongs to a feature you declared
        -- (DeclareFeature), which turns that feature off instead
        -- self->hooks is null here; install nothing yet
    --> calls PluginInit(self)   -- IPluginSelf* bundles name, version, logger, config, hooks
        -- store self pointer (stable for the plugin's lifetime)
        -- register callbacks
        -- install hooks
        -- return true (success) or false (failure, plugin is unloaded)
    --> plugin is active
    --> per-frame: engine tick callbacks fire
    --> on game events: world/player/actor callbacks fire
Game closes (or plugin hot-unloaded):
    --> calls PluginShutdown()
        -- unregister all callbacks
        -- remove all hooks
        -- free resources
        -- clear self pointer
```

---

## Plugin Manifest & Auto-Update

The modloader ships a two-pass auto-update system that runs at startup, before any plugins are loaded. Understanding it lets you ship self-updating plugins that never need users to manually replace DLL files.

### Why a manifest sidecar?

When the modloader discovers plugins it loads each DLL into the process. To check whether a newer version is available it would have to load the DLL, call `GetPluginInfo`, then potentially unload and replace it — which is impossible while the process holds a lock on the file.

A **sidecar** is a small `.json` file placed next to the plugin DLL with the same base name (e.g. `Plugins\MyPlugin.json`). The modloader reads the sidecar before loading any DLLs. Because it is plain JSON, the updater can fetch a remote manifest, compare versions, and atomically replace the DLL on disk — all without ever loading the old binary.

### Sidecar format

```json
{
  "manifest_url": "https://example.com/MyPlugin/releases/latest/download/MyPlugin-client-manifest.json"
}
```

The sidecar contains a single field: the URL where the plugin's **remote update manifest** is hosted. This URL is typically a GitHub Releases `latest/download` permalink so it always points at the newest release.

### Remote update manifest format

Hosted at the URL stored in the sidecar, fetched fresh on every boot:

```json
{
  "plugin_name":           "MyPlugin",
  "version":               "1.2.0",
  "interface_version_min": 19,
  "interface_version_max": 22,
  "download_url":          "https://example.com/releases/download/v1.2.0/MyPlugin-Client.dll"
}
```

| Field | Description |
|-------|-------------|
| `plugin_name` | Display name used in log messages |
| `version` | Version string compared against `update_state.ini` to decide whether to download |
| `interface_version_min` | The interface level the plugin needs: its `PLUGIN_NEEDS_INTERFACE`, or the SDK baseline (75) for a converted plugin that sets none, or the header's `PLUGIN_INTERFACE_VERSION` for a plugin not yet converted. A loader whose maximum is lower could not load this build, so it skips the update and keeps the copy that works |
| `interface_version_max` | Highest interface version this build supports |
| `download_url` | Direct URL to the DLL to download if an update is needed |

If `interface_version_min`/`max` are present and do not overlap `[PLUGIN_INTERFACE_VERSION_MIN, PLUGIN_INTERFACE_VERSION_MAX]`, the update is skipped entirely — the loader will not install a plugin it cannot run.

### How assets are generated by CI

The reusable workflow [.github/workflows/plugin-release.yml](.github/workflows/plugin-release.yml) handles everything automatically when a plugin uses it:

1. **Build** — MSBuild compiles the plugin DLL with `/p:ModLoaderBuildTag=<semver>` so the version tag is baked into `PluginInfo.version`.
2. **Generate manifest** — a `MyPlugin-client-manifest.json` file is written from the plugin name, computed semver tag, interface version range (read directly from `plugin_interface.h`), and the GitHub release download URL.
3. **Generate ZIP** — a `Plugins\` folder is staged containing:
   - `MyPlugin.dll` — the compiled plugin
   - `MyPlugin.json` — the sidecar pointing at the `latest/download` manifest URL
   - `MyPlugin.pdb` — PDB if present
4. **Create GitHub Release** — three assets are uploaded: the bare DLL, the manifest JSON, and the ZIP. The ZIP is the intended install package for users. With `server_build: true` the Server variant gets the same three assets.
5. **Nexus Mods** (only when `nexus_mod_id` is set) — the ZIP is uploaded, the page Version field and changelog entry are set from `UPDATE_NOTES.txt`, and `nexus/description.bbcode` replaces the page description when the file exists.

A user who installs via the ZIP gets both the DLL **and** its sidecar. From that point on the modloader handles all future updates silently.

### How the auto-update system works at runtime

`RunAutoUpdate()` runs two independent passes before `LoadAllPlugins()`:

**Pass 1 — Central manifest (modloader self-update check)**

Reads `modloader.ini` for the central manifest URL (or uses the compiled-in `AUTOUPDATE_MANIFEST_URL` baked in by CI). Fetches the JSON, reads `build_tag`, and compares it against the value stored in `Plugins\update_state.ini`. If a newer tag is found the user is notified (UI overlay on client builds). The modloader does **not** self-update — it only tells the user.

**Pass 2 — Per-plugin sidecar pass**

Scans `Plugins\*.json`. For each sidecar that has a matching `.dll`:
1. Fetches the `manifest_url`.
2. Compares the remote `version` against `[PluginVersions]` in `update_state.ini`.
3. If the versions differ and the interface version range is compatible, downloads the DLL to a `.tmp` file then atomically renames it over the old DLL.
4. Writes the new version to `update_state.ini` so the next boot is a no-op.

```
Plugins/
  MyPlugin.dll        ← binary (replaced atomically on update)
  MyPlugin.json       ← sidecar: { "manifest_url": "https://..." }
  update_state.ini    ← auto-generated state file (not user-editable)
    [AutoUpdate]
    BuildTag=v1.0.0
    [PluginVersions]
    MyPlugin.dll=1.2.0
```

Both passes respect `[AutoUpdate] Enabled=0` in `modloader.ini`. Network and parse errors are always non-fatal — the existing DLL is never removed unless the replacement download is fully written and successfully renamed.

### Configuration

`modloader.ini` (next to `dwmapi.dll`):

```ini
[AutoUpdate]
Enabled=1          ; set to 0 to disable all update checks
ManifestUrl=       ; override the compiled-in central manifest URL (optional)
```

### Shipping a self-updating plugin

To opt into auto-updates for your plugin:

1. Use the reusable workflow: add `.github/workflows/release.yml` to your plugin repo that calls `AlienXAXS/StarRupture-Plugin-SDK/.github/workflows/plugin-release.yml` pinned to an SDK release tag (copy `templates/release.yml`). Tick `dry_run` to build and package without publishing.
2. The workflow generates and publishes the manifest and sidecar automatically — no manual steps.
3. Tell users to install from the ZIP. The sidecar inside it wires up future updates automatically.

If you self-host outside of GitHub, generate the manifest and sidecar yourself following the formats above and host the manifest at a stable URL (use a `latest` permalink, not a versioned one, so users never need to update the sidecar).

---

## API Reference

The `IPluginSelf*` pointer passed to `PluginInit` is stable for the plugin's lifetime (from `PluginInit` return until `PluginShutdown` returns). Store it in a static and use it for all API calls.

---

### IPluginSelf

`IPluginSelf` is the single entry point your plugin receives. It bundles identity and all sub-interfaces:

| Field | Type | Description |
|-------|------|-------------|
| `name` | `const char*` | Plugin name from `PluginInfo` |
| `version` | `const char*` | Plugin version from `PluginInfo` |
| `logger` | `IPluginLogger*` | Logging interface |
| `config` | `IPluginConfig*` | Config read/write interface |
| `hooks` | `IPluginHooks*` | All hook and event sub-interfaces. **Null for the duration of `OnPluginLoadHooks`** -- resolve there, install in `PluginInit`. |

> **v62:** `IPluginSelf::scanner` was removed. Pattern scanning now happens only inside the
> optional `OnPluginLoadHooks` export -- see
> [Pattern Scanning](#pattern-scanning----onpluginloadhooks--ipluginhookscanner) below.

Store the pointer once in `PluginInit` and use it everywhere:

```cpp
static IPluginSelf* g_self = nullptr;

bool PluginInit(IPluginSelf* self)
{
    g_self = self;
    self->logger->Info(self, "Hello from %s v%s", self->name, self->version);
    self->config->InitializeFromSchema(self, &SCHEMA);
    self->hooks->Engine->RegisterOnInit(&OnEngineInit);
    return true;
}
```

The `plugin_helpers.h` from the SDK exposes convenience wrappers:

```cpp
IPluginSelf* GetSelf();

inline IPluginHooks*   GetHooks()   { auto* s = GetSelf(); return s ? s->hooks   : nullptr; }
inline IPluginConfig*  GetConfig()  { auto* s = GetSelf(); return s ? s->config  : nullptr; }
```

---

### IPluginLogger

Use the convenience macros from `plugin_helpers.h`. These log to `Plugins/logs/modloader.log`.

```cpp
LOG_TRACE("Very detailed trace: addr=0x%llX", addr);
LOG_DEBUG("Diagnostic: value=%d", value);
LOG_INFO ("General info");
LOG_WARN ("Something unexpected: %s", msg);
LOG_ERROR("Fatal condition encountered");
```

Macro definitions in `plugin_helpers.h`:

```cpp
#define LOG_INFO(fmt, ...) if (auto s = GetSelf()) s->logger->Info(s, fmt, ##__VA_ARGS__)
```

---

### IPluginConfig

All config functions take `const IPluginSelf* self` as their first argument. The plugin name is derived from `self->name` — no string literals required.

```cpp
// Schema-based initialization (recommended -- auto-creates INI with defaults)
self->config->InitializeFromSchema(self, &SCHEMA);

// Read
bool   b = self->config->ReadBool  (self, "Section", "Key", defaultBool);
int    i = self->config->ReadInt   (self, "Section", "Key", defaultInt);
float  f = self->config->ReadFloat (self, "Section", "Key", defaultFloat);
char buf[256];
self->config->ReadString(self, "Section", "Key", buf, sizeof(buf), "default");

// Write
self->config->WriteBool  (self, "Section", "Key", true);
self->config->WriteInt   (self, "Section", "Key", 42);
self->config->WriteFloat (self, "Section", "Key", 3.14f);
self->config->WriteString(self, "Section", "Key", "value");

// Repair a config file (adds missing keys with defaults, preserves existing values)
self->config->ValidateConfig(self, &SCHEMA);

// v85: be told when one of your own settings is changed through the ModLoader
// typedef void (*PluginConfigChangedCallback)(const char* section, const char* key, const char* newValue);
self->config->RegisterOnChanged  (self, &OnMySettingChanged);
self->config->UnregisterOnChanged(self, &OnMySettingChanged);
```

Config files are stored in `Plugins/config/<PluginName>.ini`.

`RegisterOnChanged` and `UnregisterOnChanged` need interface 85 or later and are on every build. They cover your own plugin's settings only, and your own `Write*` calls tell nobody. Pass the `IPluginSelf` received in `PluginInit`. Both are safe to call from any thread and from inside a callback, and registering the same callback again adds nothing. The callback's text pointers are valid only during the call. It runs on the thread that made the change (the render thread for the ModLoader's Config tab, the game thread for `IPluginConfigAdmin::SetSetting`) and can run while your plugin's own code runs on another thread, `PluginShutdown` included.

`UnregisterOnChanged` does not wait: a call already under way on another thread can still be running, or about to run, when it returns, so free nothing the callback uses on the strength of it. One can also start while `PluginShutdown` runs, so keep what the callback uses in static state that `PluginShutdown` never frees, such as an atomic flag. The ModLoader keeps your plugin's DLL loaded while a callback is running, and drops its callbacks when it unloads the plugin.

The two members shown above are there when `PLUGIN_NEEDS_INTERFACE` is 85 or higher, and an older ModLoader then refuses the plugin. To keep loading on older ModLoaders, set `PLUGIN_OPTIONAL_INTERFACE=85`, add `PLUGIN_EXPORT_HOST_INFO()` to one `.cpp` file and call them through `PluginOptConfigOnChanged(self->config)` and `PluginOptConfigOffChanged(self->config)`. Both return `nullptr` on a ModLoader older than interface 85: turn the feature off, or say that it needs a ModLoader with interface 85 or later. The README's [Plugin settings](README.md#plugin-settings-interface-85) section has a worked example.

---

### Pattern Scanning -- OnPluginLoadHooks / IPluginHookScanner

**v62 moved pattern scanning into its own load phase.** There is no `IPluginSelf::scanner`; the
only `IPluginHookScanner` a plugin ever sees is the one passed to the optional
`OnPluginLoadHooks` export, and every function in that table refuses a call made outside the
event. Stashing the pointer and scanning from `PluginInit` or a tick does not work -- that is the
point, not a side effect.

The reason: a plugin used to resolve its AOBs from `PluginInit`, long after the loader had
finished its own preflight and installed its own hooks. A plugin whose pattern stopped matching
after a game update loaded anyway and then either did nothing or wrote a detour over whatever now
lived at the address it guessed -- and neither the loader nor the user found out until something
behaved strangely mid-session.

```cpp
extern "C" __declspec(dllexport)
void OnPluginLoadHooks(IPluginSelf* self, IPluginHookScanner* scan)
{
    g_finishCrafting = scan->ResolveRequired(self,
        "UCrCraftingComponent::FinishCrafting",
        "40 55 53 56 57 41 56 48 8D 6C 24 ??");

    // Optional: an address whose null return your plugin actually handles.
    g_niceToHave = scan->ResolveOptional(self,
        "UCrSomething::Nice", "48 89 5C 24 ?? 57 48 83 EC 20");
}
```

**A miss refuses the plugin, unless the key belongs to a feature you declared** (see
[Features](#features----declarefeature)). `PluginInit` is never called, the DLL is freed,
and the miss is listed in the hook-failure popup (client) and by the `hookfailures` console
command (both), with a copy-to-clipboard button so a user can hand you something actionable.
`ResolveOptional` / `ReportWarning` change only the `[optional]` label on the report line, not the
verdict: a plugin that asked the loader for an address and did not get it is running against a
build it was not made for, and which half of it still works is not a question the loader or the
user can answer.

`self->hooks` is **null for the whole event**, deliberately. Resolve here, install from
`PluginInit`. A plugin that registered a callback or wrote a detour during the event would be left
with a pointer into a freed module the moment a later pattern missed.

Plugins that do not scan simply do not export `OnPluginLoadHooks`.

#### v68: a pattern must be unique, and it must be what you said it is

Two rules were added in v68. **Both refuse the plugin, and neither has an opt-out.** They apply to
plugins built against older headers too, because they live in the loader rather than in the ABI --
so a plugin that has worked for months can start being refused after a game update. That is the
intent: it was already resolving to an address nobody had checked.

**1. Exactly one match.** Two matches is not an address, it is a coin flip. Before v68 the first
match won silently, and the offset was then written into `scan_cache.ini` -- so a pattern that
stopped being unique after a game update resolved to whichever copy sat lower in the image, on
every launch, with nothing looking wrong until something misbehaved mid-session.

**2. The address must be the right KIND of thing.** A pattern that lands 0x37 bytes inside an
unrelated function still "matches". Declaring what you expect lets the loader check it against the
executable's own structure before handing the address back.

```cpp
extern "C" __declspec(dllexport)
void OnPluginLoadHooks(IPluginSelf* self, IPluginHookScanner* scan)
{
    PluginScanRequest req = PLUGIN_SCAN_REQUEST_INIT;   // always use the macro
    req.hookName = "UCrCraftingComponent::FinishCrafting";
    req.pattern  = "40 55 53 56 57 41 56 48 8D 6C 24 ??";
    req.kind     = PLUGIN_SCAN_FUNCTION_START;

    g_finishCrafting = scan->Resolve(self, &req);   // 0 on failure, already reported
}
```

| Kind | Checked against |
|------|-----------------|
| `PLUGIN_SCAN_FUNCTION_START` | The exception directory (`.pdata`): a function's primary entry, not a separated cold chunk, and at least 14 bytes long so a detour fits |
| `PLUGIN_SCAN_IN_FUNCTION` | Inside some function that has unwind info -- for mid-function anchors: a call site, a compare you want to patch |
| `PLUGIN_SCAN_CODE` | Any executable section -- for hand-written thunks and stubs that legitimately have no unwind info and so fail `FUNCTION_START` |
| `PLUGIN_SCAN_DATA` | An initialised, non-executable section |
| `PLUGIN_SCAN_VTABLE` | Data, and the first `vtableSlots` pointers each point at a function start |
| `PLUGIN_SCAN_ANY` | Nothing. Uniqueness only, and the report labels it unvalidated |

`PLUGIN_SCAN_UNSPECIFIED` is `0` and is **refused** -- a request that forgot to declare a kind does
not quietly get the weakest check. `PLUGIN_SCAN_REQUEST_INIT` sets a valid `structSize` (the loader
refuses a request without one) and a sane default for every other field, so use it rather than
zero-initialising.

Two more fields worth knowing:

- `resultOffset` is added to the match **before** the kind check. When the report says your pattern
  landed `0x37` bytes inside a function, `-0x37` is the fix.
- `followRel32At`, with `PLUGIN_SCAN_FLAG_FOLLOW_REL32` in `flags`, decodes an `E8`/`E9` at that
  offset and resolves to its target instead -- for reaching a function through a distinctive call
  site. Unlike decoding it yourself, the target still gets the kind check. It is opt-in by flag
  rather than by a sentinel because offset 0 is a perfectly ordinary place to decode a call from.

Uniqueness applies to the raw pattern matches; the kind check applies to the final address after
those two transforms. One resolve, two independent verdicts -- and the failure detail always says
which of them failed.

#### Reading a failure

```
UCrCraftingComponent::FinishCrafting  [required]
    pattern is not unique -- it matched 3 times and an AOB must resolve to exactly one address.
    Pattern: 40 55 53 56 57 41 56 48 8D 6C 24 ??
      #1  StarRuptureGameSteam-Win64-Shipping.exe+0x3F219B0  .text  function start (0x1A4 bytes)
      #2  StarRuptureGameSteam-Win64-Shipping.exe+0x41C2A37  .text  inside function +0x41C2A00 (+0x37)
      #3  StarRuptureGameSteam-Win64-Shipping.exe+0x52B1104  .rdata
```

Those RVAs paste straight into a disassembler. If a `.pdb` happens to sit next to the game exe, the
symbol name is appended too.

#### Scans see the game as it shipped

You do not have to think about the loader's own hooks. By the time your `OnPluginLoadHooks` runs,
the loader has already stamped a 14-byte JMP over the entry of `UObject::ProcessEvent`,
`AActor::BeginPlay`, `UGameEngine::Tick` and two dozen more -- which is exactly the set you are
most likely to want -- and other plugins may have patched more.

The scanner reads through all of it, so a resolve answers the same question your disassembler did:
a pattern anchored on a hooked function's entry still matches, and a pattern containing
`FF 25 00 00 00 00` does not start matching the loader's own stubs. Before v68 both of those went
wrong, and the first one could silently resolve to an unrelated address that happened to be the
only visible match.

#### Locators for other game builds

From v72 a `PluginScanRequest` can carry locators for the same function on other game builds, one
`PluginScanCandidate` per changelist. `pattern`, `kind` and the rest of the request stay what your
plugin was built against; the candidates add to them. The kind check applies whichever locator is
picked. Main module only.

```cpp
static const PluginScanCandidate kFinishCraftingRows[] = {
    // changelist, PE TimeDateStamp, SizeOfImage, pattern, flags, resultOffset, followRel32At, rva
    { 127004, 0x6702A1B3, 0x0B5D3000, "40 55 53 56 57 41 56 48 8D 6C 24 ??", 0, 0, -1, 0x3F219B0 },
    { 128786, 0x6731C4E0, 0x0B61F000, "40 55 53 56 57 41 57 48 8D 6C 24 ??", 0, 0, -1, 0x3F22A10 },
};

PluginScanRequest req = PLUGIN_SCAN_REQUEST_INIT;
req.hookName       = "UCrCraftingComponent::FinishCrafting";
req.pattern        = "40 55 53 56 57 41 56 48 8D 6C 24 ??";
req.kind           = PLUGIN_SCAN_FUNCTION_START;
req.candidates     = kFinishCraftingRows;
req.candidateCount = 2;
g_finishCrafting = scan->Resolve(self, &req);
```

The loader picks the address in this order:

1. **The row for the running changelist** (the `CL-<n>` at the end of the game's version string).
   On the very exe that row was verified on (same `imageStamp` and `imageSize`), it must land on its
   `rva`; a different answer, or a pattern not found there, fails the resolve and nothing else is
   tried. A row with a null `pattern` is an address only, and counts only on that exe; it must
   carry `imageStamp`, `imageSize` and `rva`, or the resolve fails. On another exe of the same
   changelist, a row whose pattern is not found is skipped with a warning.
2. **Agreement.** Otherwise every other locator is tried, your own `pattern` included. At least one
   must resolve, and every one that resolves must give the same address. Two different addresses
   fail the resolve, and the failure lists what each locator found.
3. Otherwise the resolve fails, as a miss.

The log says which rule picked each address:

```
[Map] MyPlugin: UCrCraftingComponent::FinishCrafting: CL-128786 row
[Map] MyPlugin: UCrCraftingComponent::FinishCrafting: no row for CL-129100; built pattern, CL-128786 row agree
```

A v71 loader refuses a v72 plugin and shows it as needing a newer mod loader, so you never have to
check whether candidates are supported.

#### Map keys (PLUGIN_SCAN_FLAG_MAP_KEY)

New to this? [Make your plugin work on every game build](MultiVersionGuide.md) is the short version.

From v72 the loader carries its own version map: rows for each game build it supports, kept up to
date by its CI. What the map holds, how the loader picks a row and how the map reaches players is in
[VersionMap.md](https://github.com/AlienXAXS/StarRupture-ModLoader/blob/main/VersionMap.md). With `PLUGIN_SCAN_FLAG_MAP_KEY`, `hookName` is a key in that map, and `pattern` and
`candidates` become your own fallback, each of which may be null. Main module only. The map also holds
rows for the dedicated server builds the loader knows (currently CL 127004), served only when the
running server exe matches that build exactly; a server plugin asks for the same keys as a client
plugin. On a server build the loader has no rows for, a key runs on your pattern and candidates
alone, as on an unknown client build (the refused names below still apply).

```cpp
PluginScanRequest req = PLUGIN_SCAN_REQUEST_INIT;
req.hookName = "UWorld::BeginPlay";              // a global key
req.pattern  = "40 53 48 83 EC 20 48 8B D9 E8 ?? ?? ?? ??"; // your fallback, or nullptr
req.kind     = PLUGIN_SCAN_FUNCTION_START;
req.flags    = PLUGIN_SCAN_FLAG_MAP_KEY;
g_beginPlay = scan->Resolve(self, &req);
```

**Keys.** For `FUNCTION_START` and `DATA` the key is global, the same for every plugin:
`"Class::Function"` or a global's name, never with a `/`. For any other kind the key is your
plugin's own site, `<PluginInfo name>/<hookName>`, kept under a fingerprint of the request: its
kind, its pattern as the loader parses it, `resultOffset` and `followRel32At` (-1 without
`PLUGIN_SCAN_FLAG_FOLLOW_REL32`). A site names no symbol, so its rows are right only for the request
they were verified with: a site key needs its own pattern, and changing the pattern or an offset
reads none of the old rows until the map has rows for the new request.

**Order.** The map's row for the running build, the latest build's row verified on this one, then
your candidates and pattern, then (for a declared feature) off, else an error: see
[Features](#features----declarefeature). Your candidates are read as in
[Locators for other game builds](#locators-for-other-game-builds). When one of your candidates has
an `rva` and is for this very exe, the map's pick must land on that `rva`, or the resolve fails as
AMBIGUOUS. Rows the map holds under the key for another kind, or for another fingerprint of a site,
are not used. A key with no rows your request can use runs on your pattern and candidates alone,
and fails with neither.

**Refused**, as a failure with nothing else tried:
- a key the map marks absent on the running build for your request (a global key for the plugins
  that row lists, a site for its fingerprint);
- any key from a plugin named `ModLoader`: the map's `ModLoader/` keys are the loader's own;
- a site key from either of two loaded plugins with the same name, because the map cannot tell
  their sites apart. Global keys still work for both.

Each request writes one `[Map]` line:

```
[Map] MyPlugin: UWorld::BeginPlay: loader map, CL-128786 row
[Map] MyPlugin: GWorld: loader map row is for another kind (data); own pattern
[Map] MyPlugin: Spawner: another loaded plugin is also named MyPlugin, so neither reads site keys (refused)
```

#### Game-class fields (ResolveField)

From v72, `scan->ResolveField` gives the offset of a game-class member on the running build, so a
game update that moves the member does not turn your read into a read of something else. Call it in
`OnPluginLoadHooks`, once per member, and use the offset it returns instead of the one you were
compiled with.

```cpp
static const PluginFieldCandidate kCraftComponentRows[] = {
    // changelist, offset, size, boolMask, member if renamed on that build
    { 127004, 0x6D8, 8, 0, nullptr },
    { 128786, 0x6E0, 8, 0, nullptr },
};

PluginFieldRequest req = PLUGIN_FIELD_REQUEST_INIT;
req.key            = "ACrCrafter::CraftComponent";
req.className      = "ACrCrafter";
req.member         = "CraftComponent";
req.size           = sizeof(SDK::ACrCrafter::CraftComponent);
req.builtCL        = 127004;
req.builtOffset    = offsetof(SDK::ACrCrafter, CraftComponent);
req.candidates     = kCraftComponentRows;
req.candidateCount = 2;
PluginFieldResult field{};
if (scan->ResolveField(self, &req, &field))
    g_craftComponentOffset = field.offset;
```

Start with no flag. A member asked for with no flag gets the running build's value from the
loader's version object map, or from the game's reflection when the map has no row, so it keeps
working when the game updates. Add a flag only when the list below says you must.

- **Reflected** (no flag): the offset comes from the game's reflection data, found by class (short
  name, or `/Script/<Module>.<Name>` when two modules share it) and member, in the class or its
  supers. The member's size must equal `size`, unless the request sets `PLUGIN_FIELD_ANY_SIZE` (with
  `size` 0): the loader then accepts the size the game reflects and returns it in
  `PluginFieldResult::size`. Use that for a member whose type differs between game builds (a float
  on one, a double on the next), and read it by the returned size, treating a size you do not handle
  as the member being absent. A size of 0 without the flag is refused as a size mismatch, so a
  request that forgot to set `size` fails instead of reading at any size; `PLUGIN_FIELD_ANY_SIZE`
  is refused with `NATIVE`, `CHECK` or `BITFIELD`, on a size row, or with a non-zero `size`. A row
  for the running changelist that disagrees with reflection is logged and reflection wins; with no
  row, reflection alone answers.
- **`PLUGIN_FIELD_NATIVE`**: a member reflection does not describe. The row for the running
  changelist answers, or `builtOffset` on `builtCL`. On any other build the request fails. The
  member must also lie inside its class as the game reflects the class (offset plus size within the
  class's size), or the request fails. So on the client a native member's class must be one the game's
  reflection knows.
- **`PLUGIN_FIELD_CHECK`**: only for code that keeps using the compiled value as it is, such as a
  struct copied by value or a buffer you hand to the game. The value must also equal what you were
  compiled with: `builtOffset` (a bitfield: its `builtCL` row), or with `member` null the class
  size. When the game changes it, the request fails: the feature that lists it is off, or the
  plugin is refused when no feature lists it. To read a member, leave the flag off.
- **`PLUGIN_FIELD_BITFIELD`**: the member must be a bool; `boolMask` is filled in.

`className` is the Dumper-7 name, prefix letter included (`ACrCrafter`, `FCrPackageTransportConnectionData`);
the member name is matched exactly. Reflected fields are read from the running game on the client and on a dedicated
server.

The rows come from the loader's own version map first, when it has the request's `key` and that key
names the same class and member (or the member one of its rows records as renamed); your
`candidates` add any changelist the map has no row for. A candidate that disagrees with the map's
row for the same changelist fails the request, and a key that names another class or member is set
aside with a log line. So a member the map holds resolves on a new build with no row of yours. The
class is compared as written, and the map's keys carry the short name, so a request whose
`className` is a `/Script/<Module>.<Name>` path reads your candidates only: a short name two modules
share cannot say which of the two classes the map's rows describe. The map's field rows cover the dedicated
server builds the loader knows too (currently CL 127004, exact match of the running server exe). On a
server build it has no rows for, a member with a candidate of your own for the running changelist
uses it, a member without one is read by reflection, and a native member is not bounded.

A failure is recorded against your plugin like a missed pattern, so it is refused with the reason
in the failure window. The log has one line per field:

```
[Map] MyPlugin: ACrCrafter::CraftComponent: loader map, CL-128786 row, as reflected (0x6E0/0x8)
[Map] MyPlugin: ACrPackageTransportReplicator::SendingTime: loader map, CL-128786 row (0x2C0/0x4)
[Map] MyPlugin: MyClass::MyMember: refused: the CL-128786 row says 0x6D8/0x8, the game says 0x6E0/0x8
[Map] MyPlugin: ACrCrafter::CraftComponent: refused: the loader map's CL-128786 row says 0x6E0/0x8, the plugin's own says 0x6E8/0x8
[Map] MyPlugin: MyClass::MyNative: refused: CL-128786 row gives 0x5C4/0x8, past the end of MyClass (0x5C8 bytes on this build)
```

#### SDK helpers (plugin_map.h, plugin_version_map.h)

Two header-only layers in the SDK's `include/` fill the requests above for you:

- **`plugin_map.h`** needs no generated header. Include it after `plugin_interface.h` and the
  Game-SDK headers. Your game build is `PLUGIN_GAME_BUILT_CL`, which the SDK's
  `PluginGameBuild.props` defines (see [Your game build](#your-game-build-plugin_game_built_cl)).
- **`plugin_version_map.h`** includes `plugin_map.h` and adds your own rows from
  `version_map.generated.h` (written by starrupture-ci's `ci/version-map.mjs`), for keys the
  loader's map does not hold yet. Include it after that header. It does not compile when the
  header's `kBuiltCL` is not your Game-SDK's `PLUGIN_GAME_BUILT_CL`, unless `PLUGIN_GAME_BUILT_CL` is 0
  (no build known), where the check passes.

#### Worked example: read a member and run on a later game build

This is the normal way to use a game value: ask the loader for it on the running build, and declare
the plugin migrated so it may run on a build it was not compiled for.

1. Set your build. Import `PluginGameBuild.props` from your `Shared.props`
   ([Your game build](#your-game-build-plugin_game_built_cl)).
2. Ask for the member with no flag, in `OnPluginLoadHooks`:

   ```cpp
   static auto g_craftComponent = SR_FIELD(SDK::UCrCraftingComponent*, ACrCrafter, CraftComponent, 0);

   extern "C" __declspec(dllexport)
   void OnPluginLoadHooks(IPluginSelf* self, IPluginHookScanner* scan)
   {
       PluginMap::ResolveFields(scan, self, g_craftComponent);
   }
   ```

3. Declare the plugin migrated, and take the SDK globals first thing in `PluginInit`:

   ```cpp
   static PluginInfo s_pluginInfo = {
       "MyPlugin", "1.0.0", "Your Name", "What this plugin does",
       PLUGIN_DECLARED_INTERFACE, PLUGIN_TARGET_CLIENT,
       PLUGIN_GAME_BUILT_CL, PLUGIN_MAP_MIGRATED
   };

   bool PluginInit(IPluginSelf* self)
   {
       PluginSdkRuntime::Init(self->hooks, self);   // first, before any early return
       ...
   }
   ```

4. Read it through the accessor, never through the compiled member:

   ```cpp
   if (auto* component = g_craftComponent.In(crafter))   // null when not resolved
       UseComponent(*component);
   ```

On a game build your plugin was not compiled for, the loader gives `g_craftComponent` the offset of
that build, so nothing needs rebuilding. If the member is gone, the feature that lists it is off,
or the plugin is refused when no feature lists it ([Features](#features----declarefeature)). Use
`PLUGIN_FIELD_CHECK` only for a struct you copy by value; every other read takes no flag. A size
you only step through takes `SR_SIZE` (see [Struct sizes](#struct-sizes-live-or-checked)).

#### Your game build (PLUGIN_GAME_BUILT_CL)

`PluginInfo::gameBuiltCL` says which game build your Game-SDK was generated from. The loader runs
your plugin on that build as it always did. On another build it runs it only if it is migrated
(`PLUGIN_MAP_MIGRATED`), which needs the value set; a plugin that is not migrated is refused
there, whatever it checks. Write a new plugin migrated from the start (see the
[worked example](#worked-example-read-a-member-and-run-on-a-later-game-build)).

The number always comes from the Game-SDK headers you compile against, so it cannot disagree with
them. `PluginGameBuild.props`, at the SDK's root, reads `build_cl.txt` in the Game-SDK folder on
your include path (`Client\` or `Server\`, the one your configuration uses) and defines
`PLUGIN_GAME_BUILT_CL` as that number. When the headers move to a newer game build, your next build
declares the newer number: you change nothing.

Import it once from your `Shared.props`, after `GameSDKRoot`, `StarRuptureSDKConfigDir` and
`PluginSDKInclude` are set:

```xml
<Import Project="$(PluginSDKInclude)\..\PluginGameBuild.props"
        Condition="Exists('$(PluginSDKInclude)\..\PluginGameBuild.props')" />
```

The SDK's own `Shared.props` imports it the same way. A plugin that does not import it declares
build 0, which the loader reads as CL-127004, so import it in every plugin.

**A `PluginGameBuiltCL` pin never fails a build.** An older `Shared.props` may set
`PluginGameBuiltCL`, and a build may pass `/p:PluginGameBuiltCL=<CL>`. It is only a fallback:

| The Game-SDK folder has | The plugin declares | The build prints |
|---|---|---|
| `build_cl.txt`, and there is no pin or the pin is the same | the file's number | nothing |
| `build_cl.txt`, and the pin is different | the file's number | warning `PLUGINCL004`, naming both numbers |
| no usable `build_cl.txt` (missing, empty, not a number), and a pin | the pin | warning `PLUGINCL001` (it could not be checked) |
| no usable `build_cl.txt` and no pin | 0 (no define), as before | nothing |

To stop a `PLUGINCL004` warning, delete the `PluginGameBuiltCL` line from your `Shared.props`; the
plugin declares the same number either way.

**Which build the SDK's Game-SDK gives you.** The `StarRupture SDK` submodule holds one Client
SDK and one Server SDK, each with a `build_cl.txt`. The Client SDK is CL-130045 and the Server
SDK is CL-127004, so a plugin built from this SDK declares 130045 on a `Client` configuration and
127004 on a `Server` one. A plugin that is not migrated is refused on any other game build, so a
Client plugin built this way is refused on a CL-127004 client. To run on both, make it
multi-version: set `PLUGIN_MAP_MIGRATED` and read its per-build game values from the loader's
version object map (see the
[worked example](#worked-example-read-a-member-and-run-on-a-later-game-build)).

**A plugin that must stay on CL-127004.** Build it against the CL-127004 Game-SDK, the commit
`659656c` of the Game-SDK repository. That commit has no runtime overrides
([Blueprint calls and the world](#blueprint-calls-and-the-world-on-another-game-build)), so a
`Client` build that includes `plugin_map.h` stops with an error. To keep that commit as it is,
define `PLUGIN_ALLOW_DUMPED_ADDRESSES` in your project's preprocessor definitions. Only do this in
a plugin made for one game build: you give up the running build's Blueprint function lookup and
world pointer, so Blueprint calls and `SDK::UWorld::GetWorld()` stay as that Game-SDK compiled
them. A `Server` build needs no definition.

1. Check out the Game-SDK at `659656c`, then point your build at that checkout. Override the one
   property your `Shared.props` builds its include path from:
   - it sets `StarRuptureSDKConfigDir`: override `StarRuptureSDKConfigDir`;
   - else it sets `GameSDKRoot`: override `GameSDKRoot`;
   - else it uses `SolutionDir` (the `StarRupture SDK` folder under it): override `SolutionDir`.

   For example `/p:GameSDKRoot=<path to that checkout>`. Overriding a property your
   `Shared.props` does not use has no effect.
2. Set `PluginGameBuiltCL` to 127004 in your `Shared.props`, or build with
   `/p:PluginGameBuiltCL=127004`. That commit has no `build_cl.txt`, so the pin is what the plugin
   declares (with warning `PLUGINCL001`, because it could not be checked). Without a pin the
   plugin declares 0, which the loader also reads as 127004.

Passing `/p:PluginGameBuiltCL=127004` against the CL-130045 headers does not make a 127004
plugin: the headers win and the plugin declares 130045. Only 127004 headers do.

The release workflow takes the Game-SDK from the Plugin SDK it checks out (the submodule the
checkout pins), so a Client release made from this SDK is built, and declared, at CL-130045. To
release a plugin on the older Game-SDK, set `sdk_ref` to an older Plugin SDK tag.

```cpp
#include "plugin_map.h"

static uintptr_t g_beginPlay = 0;
static uintptr_t g_fatalCall = 0;
static SDK::UWorld** g_gworld = nullptr;
static auto g_craftComponent = SR_FIELD(SDK::UCrCraftingComponent*, ACrCrafter, CraftComponent, 0);

extern "C" __declspec(dllexport)
void OnPluginLoadHooks(IPluginSelf* self, IPluginHookScanner* scan)
{
    // A game function, by its global key; the pattern is your fallback (may be nullptr).
    g_beginPlay = PluginMap::Function(scan, self, "UWorld::BeginPlay",
        "40 53 48 83 EC 20 48 8B D9 E8 ?? ?? ?? ??");
    // A game global, kind DATA.
    g_gworld = PluginMap::Global<SDK::UWorld*>(scan, self, "GWorld");
    // A site of your own, read as "MyPlugin/FatalReportCall": an E8 inside a function.
    g_fatalCall = PluginMap::Site(scan, self, "FatalReportCall", "E8 ?? ?? ?? ?? 48 8B 4C 24 ??",
        PLUGIN_SCAN_IN_FUNCTION);
    // Members for the running build.
    PluginMap::ResolveFields(scan, self, g_craftComponent);
}

extern "C" __declspec(dllexport)
bool PluginInit(IPluginSelf* self)
{
    PluginSdkRuntime::Init(self->hooks, self);   // first, before any early return
    // ...
}

// Later, on the game thread:
if (auto* component = g_craftComponent.In(crafter))   // null when not resolved
    UseComponent(*component);
SDK::UWorld* world = PluginSdkRuntime::GetWorld();     // instead of SDK::UWorld::GetWorld()
```

| Helper | What it does |
|--------|--------------|
| `PluginMap::Function(scan, self, key, pattern, kind, flags, resultOffset, followRel32At)` | `Resolve` with `PLUGIN_SCAN_FLAG_MAP_KEY` (see [Map keys](#map-keys-plugin_scan_flag_map_key)). `kind` defaults to `FUNCTION_START`; `flags` takes `OPTIONAL` and `FOLLOW_REL32` as before. 0 = a recorded failure. |
| `PluginMap::FunctionAs<Fn>(...)` | The same, as a function pointer: `FunctionAs<void (*)(SDK::UWorld*)>(...)`. |
| `PLUGIN_MAP_PATTERN(pattern)` | The pattern when CI builds your plugin to read its keys (it defines `SR_KEY_SOURCE_BUILD`), otherwise null. Wrap the pattern of a global function or data key in it, and a shipped build relies on the loader's map for that key and fails if the map lacks it. Not for `Site`, which needs its pattern at run time: `PluginMap::FunctionAs<void (*)(SDK::UWorld*)>(scan, self, "UWorld::BeginPlay", PLUGIN_MAP_PATTERN(kBeginPlayPattern))`. |
| `PluginMap::Global<T>(scan, self, key, pattern = nullptr)` | A global by name, kind `DATA`, as a `T*`. |
| `PluginMap::Site(scan, self, hookName, pattern, kind, ...)` | Your own site, `<PluginInfo name>/<hookName>`, kept under the request's fingerprint: it needs its own pattern. |
| `PluginMap::Feature`, `PluginMap::DeclareFeatures(scan, self, features...)` | A part of the plugin that can be off while the rest runs (see [Features](#features----declarefeature)). `feature.On()` is false once a key of it did not resolve. |
| `PluginMap::Request(key, pattern, kind, ...)` | The request the helpers send, not sent, for adding `candidates` before you call `Resolve` yourself. |
| `SR_FIELD(T, Class, Member, flags)` | A `PluginField<T>`: `In(object)` gives the member or null. `flags` takes `PLUGIN_FIELD_NATIVE` and `PLUGIN_FIELD_CHECK`. |
| `SR_BITFIELD(Class, Member)` | A `PluginBitField`: `Get(object)` and `Set(object, value)`. |
| `SR_FIELD_ANY_SIZE(Class, Member, flags)` | A `PluginFieldSpec` requested with `PLUGIN_FIELD_ANY_SIZE` (size 0), for a reflected member whose size differs between builds. After the request, `resolvedSize` holds the size the loader reports on the running build and `offset` where it is. |
| `SR_NATIVE_ANY_SIZE(T, Class, Member, offset)` | A `PluginField<T>` requested with `PLUGIN_FIELD_NATIVE \| PLUGIN_FIELD_ANY_SIZE` (size 0): a member reflection does not describe, at its compiled `offset`, whose size differs between builds. `resolvedSize` holds the size the loader reports on the running build. Needs loader v1.23.2 or later. List its key in a `PluginMap::Feature`: on an older loader that refuses it, only that feature turns off and the plugin still loads. |
| `SR_SIZE_CHECK(Class)` | A checked class size: the request fails on a build where the class's size changed. |
| `SR_SIZE(Class)` | An unchecked class size: `resolvedSize` holds the size the game reflects on the running build. Step through an array with it using `PluginMap::ElementAt` (see [Struct sizes: live or checked](#struct-sizes-live-or-checked)). 0 = not resolved. |
| `PluginMap::ElementAt(array, index, size)` | The address of element `index` of a game `TArray` (or, with `ElementAt(data, count, index, size)`, of a buffer), stepped by the `SR_SIZE` row's `resolvedSize`, not a `sizeof`. Null when the array is empty, `index` is out of range or the size did not resolve. |
| `PluginMap::StructBuffer(size)` | A zeroed, 16-aligned block of an `SR_SIZE` row's `resolvedSize`; empty when the size did not resolve. See [When a struct's size can change](#when-a-structs-size-can-change-live-size-check-buffer-map-walk). |
| `PluginMap::ParamsBlock(parmsSize, params)`, `PluginMap::Call(object, function, block)` | A `ProcessEvent` parameter block sized from the function's live `ParmsSize`, with each parameter at its reflected offset; invalid when a parameter does not fit. |
| `SR_PARAMS_SIZE(Class, Function)`, `SR_PARAM(Class, Function, Param)`, `PluginMap::ParamsBlockOf(size, { &param, ... })` | A function's `ParmsSize` and one parameter's offset and size as the running game reflects them (`Params::<Class>_<Function>`), and the `ParamsBlock` built from them. Also for a Blueprint class that is not loaded yet: pending until `PluginMap::ResolveLateFields` resolves it from the game thread. Needs loader v1.23.2 or later. |
| `PluginMap::ScriptMapView(map, MapLayout(...))`, `ScriptSetView(set, SetLayout(...))` | Walks a game `TMap` / `TSet` at the stride computed from the live key and value sizes: `ForEach`, and `Find` by key. Invalid, with a `Reason()`, when the layout is not the container's. |
| `PluginMap::EnumValue(enumName, entry, value)` | A game enum entry's number, read by name from the running game's `UEnum`: `Found` (written to `value`), `EntryMissing` or `EnumMissing`. Game thread only; look it up once and keep it. |
| `PluginMap::ResolveFields(scan, self, fields...)` | `ResolveField` for each, every one asked even after a failure, so the log lists them all. Sends `PLUGIN_GAME_BUILT_CL` as `builtCL`. True when all resolved. |
| `PluginVersionMap::Attach(request)`, `PluginVersionMap::ResolveFields(...)` | `plugin_version_map.h`: the same with your generated rows for the key and its `kBuiltCL`. |
| `PluginSdkRuntime::Init(self->hooks, self)`, `GetWorld()`, `Globals()` | Points your copy of the SDK's `GObjects` and `FName::AppendString` at the running build's, from `GetSdkGlobals`. `Init` also hands the SDK the running build's Blueprint function lookup (client only) and world pointer (see [Blueprint calls and the world](#blueprint-calls-and-the-world-on-another-game-build)). `GetWorld()` replaces `SDK::UWorld::GetWorld()`: it gives the game viewport's world, not `GWorld` (see [GetWorld](#getworld-the-viewports-world)). Game thread only. |
| `PluginLazyField<T>{ "Member" }` | A member the plugin can live without: a Blueprint (`_C`) member, which has no SDK offset, or a native member whose feature turns off when it is missing. `In(hooks->ObjectProperties, object)` looks it up by name on first use, checks its size against `sizeof(T)` and caches the offset per class; null when it is not there. Game thread only. |

#### Struct sizes: live or checked

A struct's size on a game build is whatever the game's reflection says, so the loader can answer
it for any build. What a plugin does with the size decides which row to ask for.

- **Only stepping through an array** of the struct, reading each element through resolved member
  offsets: use `SR_SIZE(FStruct)` and `PluginMap::ElementAt`. The size is the running build's, so a
  build that adds a member to the struct does not turn the plugin off, and a plugin that never
  indexes with `sizeof` cannot step into the wrong bytes.
- **Anything that bakes the compiled layout into code**: use `SR_SIZE_CHECK(FStruct)`. That is a
  copy of the struct by value, a `ProcessEvent` parameter block or return value, a buffer you hand
  to a native function to fill, and a `TMap` or `TArray` of the struct that the compiled code
  indexes. The loader cannot change compiled code, so the request fails on a build where the size
  moved, and the feature turns off instead of reading the wrong bytes.
  Before reaching for it, see [When a struct's size can change](#when-a-structs-size-can-change-live-size-check-buffer-map-walk):
  most of these uses can read in place, copy the members they need, or use a buffer or a map walk of the live size.

```cpp
static auto g_skillSize = SR_SIZE(FCrSkillData);        // stepped through: the live size
static auto g_paramsSize = SR_SIZE_CHECK(FCrEnviroWaveSettings);   // returned by value: checked
...
PluginMap::ResolveFields(scan, self, g_skillSize, g_paramsSize);
...
for (int32_t i = 0; i < skills.Num(); ++i)
    if (const uint8_t* skill = PluginMap::ElementAt(skills, i, g_skillSize))
        UseSkill(skill + g_skillLevel.offset);
```

Typed `TArray<SDK::FStruct>` indexing in the same code is compiled with the old size, so do not mix
it with a live size. The [rule 3 check](#rule-3-check----no-direct-reads-of-game-members) judges
each site: a `TArray<SDK::FStruct>` variable that is only passed to `PluginMap::ElementAt`
(with the `SR_SIZE` spec) or asked `Num()` is fine, but any other use of it (`arr[i]`, `GetData() + i`)
still asks for `SR_SIZE_CHECK`, however many other places in the file step by the live size.

##### Game enums by name

The numbers of a game enum can change in an update, and its entry names are what the game saves.
`PluginMap::EnumValue` reads an entry's number from the running game's `UEnum` by name:

```cpp
int64_t deconstruct = 0;
switch (PluginMap::EnumValue("ECrPlayerControlState", "DeconstructMode", deconstruct))
{
case PluginMap::EnumLookup::Found:        break;               // use `deconstruct`
case PluginMap::EnumLookup::EntryMissing: /* log once, skip the path that needs it */ break;
case PluginMap::EnumLookup::EnumMissing:  /* the enum is not loaded (yet): try again later */ break;
}
```

It reads UObjects, so it runs on the game thread only, and it walks every loaded object, so call
it once when the feature first runs and keep the value. `value` is written only on `Found`.

#### When a struct's size can change: live size, check, buffer, map walk

A plugin never depends on the compiled size or layout of a game struct, because an update can
change either. The loader gives the running build's value for each: a struct's size
(`resolvedSize` of an `SR_SIZE` row) and a member's offset (the field accessor's `.In(object)`).
Some code cannot use them as they are, because it holds, copies or walks the struct with a
compiled C++ type (`SDK::FStruct value = *ptr`, `FStruct helper{}`, `uint8_t buf[0x30]`,
`TMap<FKey, FStruct>`). Take the first of these that fits:

1. **Don't copy the struct.** Read the members you need in place, through `.In(ptr)`, inside the
   tick that fetched the pointer. The struct's size does not matter, only the members' offsets.
2. **Copy only the members you need** into a small struct the plugin owns, filled through `.In()`.
   Its layout is yours and never changes.
3. **Use a run-time sized buffer** (`PluginMap::StructBuffer`, `PluginMap::ParamsBlock`) only when
   the game has to fill or receive the whole struct: a native constructor, a `ProcessEvent` return
   or parameter, or a saved copy that gets written back whole.
4. **Use the map walk** (`PluginMap::ScriptMapView`, `ScriptSetView`) for a `TMap` or `TSet` whose
   key or value is such a struct.

All four take their sizes from `SR_SIZE` rows, so a build that resizes the struct does not turn the
plugin off. A feature whose size row did not resolve (`resolvedSize` is 0) is off: the helpers
below come back empty instead of guessing.

##### 1. Read in place

```cpp
static auto g_waveSize = SR_SIZE(FCrEnviroWaveSettings);
static PluginField<float> g_waveDuration = SR_FIELD(float, FCrEnviroWaveSettings, Duration, 0);
...
// `settings` points at the game's struct, fetched this tick. No copy, no sizeof.
if (const float* duration = g_waveDuration.In(settings))
    UseDuration(*duration);
```

##### 2. Copy the members you need

```cpp
struct WaveSnapshot { float duration = 0.0f; int32_t stage = 0; };   // ours: this layout never moves

bool Snapshot(const void* settings, WaveSnapshot& out)
{
    const float* duration = g_waveDuration.In(settings);
    const int32_t* stage = g_waveStage.In(settings);
    if (!duration || !stage)
        return false;                       // a member did not resolve: the feature is off
    out.duration = *duration;
    out.stage = *stage;
    return true;
}
```

The snapshot is plain data, so it is safe to keep past the tick; the game's pointer is not.

##### 3. A buffer of the live size

`PluginMap::StructBuffer` is a zeroed block of a resolved struct's `resolvedSize`, aligned to 16
bytes. It is empty when the size did not resolve, and the caller turns its feature off. Members are
read and written through the same accessors as the game's own struct: `field.In(buffer.Data())`.

```cpp
static auto g_helperSize = SR_SIZE(FCrMassEntityReplicationHelper);
...
PluginMap::StructBuffer helper(g_helperSize);
if (!helper)
    return;                                 // size unresolved: skip
g_helperConstruct(helper.Data(), entityManager);    // the game's native constructor fills it
if (const uint8_t* handle = g_helperHandle.In(helper.Data()))
    Use(handle);
```

`CopyFrom(src)` and `CopyTo(dst)` move a whole game struct of that size in and out, for a saved
copy that is written back later.

For a `ProcessEvent` call whose return value or parameters include such a struct, build the
parameter block from the function's live `ParmsSize` and the reflected offset and size of each
parameter you touch, with `PluginMap::ParamsBlock`. A parameter that does not fit inside the live
`ParmsSize` makes the block invalid, so a changed function turns the feature off instead of
writing out of bounds. `PluginMap::Call` does nothing with an invalid block.

```cpp
// parmsSize: the function's live UFunction::ParmsSize, as BetterCheats reads it.
// retOffset, retSize: the ReturnValue property's reflected offset and size.
PluginMap::ParamsBlock call(parmsSize, { { "ReturnValue", retOffset, retSize } });
if (!call)
    return;
if (!PluginMap::Call(wave, function, call))    // wave->ProcessEvent(function, call.Data())
    return;
if (const uint8_t* result = g_waveDuration.In(call.Param("ReturnValue")))
    UseDuration(*result);
```

The loader gives you those offsets and the `ParmsSize` itself. Ask for the function's Dumper-7
parameter struct, `Params::<Class>_<Function>`, as a class: `SR_PARAMS_SIZE(Class, Function)` is its
size (the function's `ParmsSize`, in `resolvedSize`) and `SR_PARAM(Class, Function, Param)` is one
parameter (its reflected offset in `offset`, its size in `resolvedSize`; `Param` is `ReturnValue` for
the return). `Class` is the game's class name without its prefix letter, as Dumper-7 spells it in the
struct. `PluginMap::ParamsBlockOf` turns the resolved rows into a block. A function name that more
than one class has, or none, is refused, so the feature is off. Needs loader v1.23.2 or later. List its key in a `PluginMap::Feature`: on an older loader that refuses it, only that feature turns off and the plugin still loads.

`Class` may be a Blueprint generated class (`WBP_InventorySlot_C`). The game loads it with the
screen that uses it and frees it again, so it is normally not loaded in `OnPluginLoadHooks`: the
rows then stay unresolved, the key is pending (not refused, no failure popup) and the feature that
lists it is off. Keep the `IPluginHookScanner*` and call `PluginMap::ResolveLateFields` from the
game thread, for example once per tick, until it returns true, then set the feature's enabled flag.
It asks only the rows still unresolved; the loader looks at the game at most every two seconds per
key and never once resolved. The numbers then hold for the process, even when the class is freed
and reloaded. Only parameters count, not the locals of the Blueprint function. This needs a loader
with `PLUGIN_FIELD_LATE` (interface v75, loader v1.23.2 or later); an older loader
ignores the flag and refuses a Blueprint class, so the feature stays off there. List its key in a `PluginMap::Feature`: on an older loader that refuses it, only that feature turns off and the plugin still loads. While pending,
`ParamsBlockOf` is invalid. To check that one parameter is the only one, compare the block size
with that parameter's end: `block.Size() == inSize.offset + inSize.resolvedSize`.

```cpp
static auto g_stageSize   = SR_PARAMS_SIZE(CrEnviroWaveSubsystem, GetCurrentStageSettings);
static auto g_stageReturn = SR_PARAM(CrEnviroWaveSubsystem, GetCurrentStageSettings, ReturnValue);
// ... PluginMap::ResolveFields(scanner, self, g_stageSize, g_stageReturn, ...) in OnPluginLoadHooks

PluginMap::ParamsBlock call = PluginMap::ParamsBlockOf(g_stageSize, { &g_stageReturn });
if (!call || !PluginMap::Call(wave, function, call))
    return;
const uint8_t* settings = call.Param("ReturnValue");
```

`StructBuffer` and `ParamsBlock` are for the game thread, like any `ProcessEvent`.

##### 4. Walking a TMap or TSet

The compiled `SDK::TMap<FKey, FValue>` steps its storage by `sizeof(FValue)`, which is wrong the
moment the game resizes the value. `PluginMap::ScriptMapView` (and `ScriptSetView` for a `TSet`)
walks the live elements at the stride computed from the live key and value sizes, skips the holes
of the sparse array through its allocation flags, and yields key and value pointers.

```cpp
static auto g_bindingSize = SR_SIZE(FCrContextualInputBinding);
...
// `bindings` is the TMap member of the object, from its field accessor.
const PluginMap::ScriptSetLayout layout = PluginMap::MapLayout(
    sizeof(SDK::FGameplayTag), alignof(SDK::FGameplayTag),     // the key: an engine type
    g_bindingSize.resolvedSize, bindingAlign);                 // the value: the live size
PluginMap::ScriptMapView map(g_bindings.In(object), layout);
if (!map)
{
    LogOnce(map.ReasonText());              // the layout is not this container's: feature off
    return;
}
map.ForEach([&](uint8_t* key, uint8_t* value) { /* g_bindingAction.In(value) ... */ });
uint8_t* sprint = map.Find([&](const uint8_t* key) { return SameTag(key, sprintTag); });
```

`Find` is a linear walk comparing keys, which is fine for the small maps a game keeps by tag.
Use it where the code would call `TMap::operator[]` or `Find` on the compiled type. A walk fails
closed: when the layout cannot be this container's the view is invalid, says why in `Reason()` /
`ReasonText()`, and yields nothing. Use the pointers inside the tick that fetched the map.

The layout is Unreal Engine 5's script layout, the arithmetic of `FScriptMap::GetScriptLayout`,
`FScriptSet::GetScriptLayout` and `FScriptSparseArray::GetScriptLayout`: the pair is the key and
then the value at its alignment, the set element adds the two `int32` hash links, and the sparse
array pads the element to hold a two-`int32` free-list link. The loader's reflection does not
expose an `FMapProperty`'s stored layout, so the layout is computed from the sizes and alignments
you pass. Sizes come from `SR_SIZE` rows. An alignment is the live `UStruct::MinAlignment` of the
struct (a game struct keeps it across a resize unless its members change); an engine type such as
`FName` or `FGameplayTag` has a fixed one. Each view checks the container before it yields
anything: the counts, the used-slot bits, the free list and every element's hash fields must agree
with the layout, which a wrong stride or alignment does not do.

#### GetWorld: the viewport's world

`PluginSdkRuntime::GetWorld()` returns `UEngine::GameViewport->World`, the world the player sees.
`SDK::UWorld::GetWorld()` returns the engine's `GWorld` global, and that is not always the same
world. A plugin that creates a world of its own (MiniMap's sprite capture world is one: a preview
world the engine is not told about) can leave `GWorld` pointing at it. Every plugin reading `GWorld`
then sees a world with no game state and no player, and waits for the game world for the rest of the
session. The viewport's world cannot be such a world, because only the engine's own world context
puts a world in the viewport. That same context keeps `GWorld`, so on travel and loading both go
null together, and code that waits for a null world to pass behaves as before.

On the SDK's own game build the two members are read at their compiled offsets. On any other build
they are looked up by name in the running game's reflection and their size is checked, the way the
loader's map reads a reflected member (`PluginLazyField`, through `hooks->ObjectProperties`).
`GetWorld()` falls back to `GWorld` only when there is no engine or no viewport yet (before the
engine is up, and on a dedicated server, which has no viewport), or when a member is not found.

The loader does the same for its own reads (`SdkGlobals::GetWorld`), and its world-start events pass
the world that began play, not a global getter's result.

With `PLUGIN_GAME_BUILT_CL` 0 the loader does not know your build, so through `PluginMap::ResolveFields`
a `PLUGIN_FIELD_NATIVE` member resolves only from a row for the running build, and a checked bitfield
fails. `PluginVersionMap::ResolveFields` sends the generated header's `kBuiltCL` instead, so a native
member's `builtOffset` still applies on that build.

#### Blueprint calls and the world on another game build

The Game-SDK finds the function behind a Blueprint call, and the world behind
`SDK::UWorld::GetWorld()`, at fixed addresses of the build it was dumped from. Its runtime
overrides let `PluginSdkRuntime::Init` replace both with the running build's. To pick this up,
rebuild your plugin:

1. Build with this SDK and the Game-SDK that comes with it (`StarRupture SDK`). If a client build
   stops with `This Game-SDK has no runtime overrides`, you are including `plugin_map.h` after a
   Game-SDK without them. Move to one that has them, or, in a plugin made for one game build,
   define `PLUGIN_ALLOW_DUMPED_ADDRESSES`. For a Game-SDK you dumped yourself, run the script from
   a Game-SDK that has them, with Node:
   `node <path to apply-runtime-overrides.mjs> <your Game-SDK root>`. It edits the `Client` and
   `Server` folders, is safe to run again, and writes nothing if the dumped code is not what it
   expects.
2. Compile the Game-SDK's `CoreUObject_functions.cpp` in your plugin project. A client build uses
   `UClass::GetFunction` from it.
3. Call `Init` first in `PluginInit` and pass your plugin's `self`. Without `self` the lookup
   writes nothing to the log.

```cpp
extern "C" __declspec(dllexport) bool PluginInit(IPluginSelf* self)
{
    PluginSdkRuntime::Init(self->hooks, self);   // first, before any early return
    return true;
}
```

**Blueprint calls** here are the Client Game-SDK functions that find their function through
`InSDKUtils::FindFunctionChecked`. After `Init`:

| The ModLoader | What a Blueprint call does | Log |
|---|---|---|
| supplies the engine's function lookup for the running build | Uses it. A function it cannot find: the call does nothing. | A warning, once for each function name |
| does not have this lookup (an older loader), or gives no usable SDK globals | Searches the object's own class and its parent classes, on every game build. This does not find a function that only an interface declares: that call does nothing. Updating ModLoader fixes it. | With `self`: a note at `Init`, then a warning once for each function name not found |
| has the lookup, but its version object map has no entry for the running build | Every Blueprint call does nothing. | One warning at `Init` |

A call that does nothing returns default (zeroed or empty) values, so check what you get back.
Game-SDK functions that look their function up themselves
(`StaticClass()->GetFunction(...)`) are unchanged: calling one whose function is missing on the
running build can still crash.
`Init` still returns false when the loader has no usable SDK globals. A dedicated server build is
not affected: its Game-SDK has no such lookup, and `Init` installs none.

**The world.** When `Init` returns true and the loader found `GWorld`, `SDK::UWorld::GetWorld()`
reads it. With no `GWorld` from the loader, it works as the Game-SDK compiled it on that Game-SDK's
own build (`PluginSdkRuntime::OnSdkBuild()`) and returns null on any other. When `Init` returns
false, it works as compiled, which is right only on that Game-SDK's own build. Keep using
`PluginSdkRuntime::GetWorld()` ([above](#getworld-the-viewports-world)).

#### Features -- DeclareFeature

A feature is a part of your plugin that can be off while the rest runs. Without one, every key you
resolve is core: one miss after a game update refuses the whole plugin. With one, a miss on a key
the feature lists turns off only that feature.

**Declare.** `IPluginHookScanner::DeclareFeature(self, &desc)` (appended in v73;
`PluginFeatureDesc` in `plugin_interface.h`), or `PluginMap::DeclareFeatures` from `plugin_map.h`.
Call it in `OnPluginLoadHooks`, before the resolves it covers; a miss before the declaration is a
core miss.

| Member | Meaning |
|---|---|
| `id` | Unique within the plugin. Used in the log. |
| `title` | What a player reads. Plain English, the thing they would notice missing: "Mining laser tuning", not `ADroneLaser hooks`. |
| `keys` | At least one: the `hookName` of a Function, Global or Site request, or a field's `"Class::Member"`. A key listed by two features turns both off. Build it with `PluginMap::KeysOf(rows...)`. |
| `configKeys` | The `"Section.Key"` config entries the feature drives (`"Section.*"` for a section). May be empty. |
| `enabled` | Set true on declare, false on a miss. `PluginMap::Feature::On()` reads it. |

```cpp
static PluginMap::Feature s_laser{ "laser", "Mining laser tuning",
    { "ADroneLaser::Beam", "ADroneLaser::Fire" }, { "Drone.LaserScale" } };

PluginMap::DeclareFeatures(scan, self, s_laser);
g_beam = PluginMap::Function(scan, self, "ADroneLaser::Beam", "48 89 5C 24 ?? 57");
// ... in PluginInit:  if (s_laser.On()) InstallLaserHooks();
```

`ExamplePlugin/plugin.cpp` declares one feature the same way. Check `On()` before installing
anything the feature depends on, and before reading its fields.

**Shared keys.** List a key in every feature that uses it, so its miss turns off exactly those
features. Leave a key core (in no feature) only when the plugin can do nothing without it, such as
the object or hook every feature starts from: its miss refuses the plugin. Build the lists from the
rows themselves, `PluginMap::KeysOf(SR_FIELD rows, SR_SIZE_CHECK rows, "hook keys"...)`, so a typo
cannot leave a key core. `PluginMap::ValueOr(field, object, fallback)` reads a member whose feature
may be off.

**Mass entity helpers.** `PluginMap::ResolveMassEntityManager(scanner, self)` asks the loader for
`UMassEntitySubsystem::EntityManager` (a native row, so it has no Game-SDK name) and
`PluginMap::MassEntityManagerOf(subsystem)` returns the `FMassEntityManager*`, or null when the member
did not resolve. List `PluginMap::MassEntityManagerField` in the features that use it. Do not read the
subsystem at a fixed offset. `ResolveMassSignalWorld`, `MassSignalWorldField()` and `MassSignalWorldOf`
do the same for `UMassSignalSubsystem::CachedWorld`; they are templates so only a plugin that includes
`MassSignals_classes.hpp` needs the class.

**Resolution order, then what a miss costs.** For a function key (fields: see
[Game-class fields](#game-class-fields-resolvefield)):

1. The loader's map row for the running changelist (CL).
2. Otherwise the row of the latest CL the map has one for, rescanned on this build; it counts only
   if its pattern resolves here, uniquely and as your request's kind.
3. Otherwise your own pattern and candidates, where every locator that resolves must agree.
4. Otherwise the key is unresolved: a declared feature turns off, and a key outside any feature
   refuses the plugin (an error in the failure window).

The loader's [Selection](https://github.com/AlienXAXS/StarRupture-ModLoader/blob/main/VersionMap.md#selection)
has the full rules (absent rows, AMBIGUOUS, shared names).

**What players see.** The plugin loads. The failure window lists each
feature that is off by its `title`, with the key and the reason; `ModLoader.log` gets one line,
`[Map] MyPlugin: feature "Mining laser tuning" is off: ADroneLaser::Beam (...)`. The config entries
in `configKeys` are reported as off (`PluginHookReport::ConfigOffReason`): the settings page shows
them as off, with the reason; their stored values are kept, so the setting returns when the feature
does.

**When the plugin is still refused.** `PluginInit` is not called and the plugin is listed as failed
or incompatible for:
- an interface newer than the loader's: a v73 plugin (the first with `DeclareFeature`) on a v72
  loader shows as needing a newer mod loader. An older interface is never refused for its age; a
  plugin before v70 is judged as built for a game build before CL-127004, below;
- no built CL: a tail that sets `PLUGIN_MAP_MIGRATED` but names no game build is refused on every
  build, and on another build than its own a plugin must be migrated (see
  [Admission](https://github.com/AlienXAXS/StarRupture-ModLoader/blob/main/VersionMap.md#admission));
- the core globals missing: `GetSdkGlobals` returned none (the loader could not find GObjects,
  `FName::AppendString` or `GWorld`), or `PluginInit` did not take them;
- any unresolved key that is in no declared feature.

**`PluginInfo` (v72).** Two members follow `pluginTarget`. The six-member initializer above still
compiles, and fills them with `PLUGIN_GAME_BUILT_CL` and 0. Once your plugin meets the checklist
below, write all eight:

```cpp
static PluginInfo s_pluginInfo = {
    "MyPlugin",
    "1.0.0",
    "Your Name",
    "What this plugin does",
    PLUGIN_DECLARED_INTERFACE,
    PLUGIN_TARGET_CLIENT,
    PLUGIN_GAME_BUILT_CL,   // the game build your Game-SDK was generated for
    PLUGIN_MAP_MIGRATED     // only a migrated plugin may run on another game build
};
```

**Migration checklist.** Set `PLUGIN_MAP_MIGRATED` only when all of these hold:

1. `PLUGIN_GAME_BUILT_CL` is not 0: your `Shared.props` imports `PluginGameBuild.props`, which reads it
   from your Game-SDK headers ([Your game build](#your-game-build-plugin_game_built_cl)).
2. Every game function you reach through an address comes from `PluginMap::Function`, `FunctionAs`,
   `Global` or `Site`, or a `Resolve` request with `PLUGIN_SCAN_FLAG_MAP_KEY`.
3. Every member of a game class you read or write through the compiled SDK is an `SR_FIELD`, an
   `SR_BITFIELD` or a `PluginLazyField`, or sits in a struct whose size an `SR_SIZE_CHECK` covers
   (a struct you copy by value). A `TArray` of a struct that you only step through takes an
   `SR_SIZE` row and `PluginMap::ElementAt` instead. The engine's and Dumper-7's
   own members (`UObject::Class`, `FName`, `TArray`'s data and count) stay compiled in.
4. `PluginInit` calls `PluginSdkRuntime::Init(self->hooks, self)` as its first statement, before any
   early return, and the plugin calls `PluginSdkRuntime::GetWorld()`, never
   `SDK::UWorld::GetWorld()`.
5. `PluginMap::ResolveFields` (or `PluginVersionMap::ResolveFields`) asks for every field and size
   row in `OnPluginLoadHooks`.

**What the loader does with the flag.** It judges a plugin against the game build the plugin was
compiled for (`PLUGIN_GAME_BUILT_CL`), not the loader's. On any other build it lists, the plugin runs
only if it is interface v72 or later, sets `PLUGIN_MAP_MIGRATED` and calls `GetSdkGlobals` in
`PluginInit`; otherwise it is listed as **Incompatible**. The rule, with the cases for a plugin before
v72 and for a tail that names no build, is in [Admission](https://github.com/AlienXAXS/StarRupture-ModLoader/blob/main/VersionMap.md#admission).

#### When a server turns your plugin off

A server you join can turn a client plugin off as a whole (`IsDeniedByHost` reads 1). From interface
83, while that lasts, the loader skips the plugin's function hooks (`Hooks->Install`) and does not
call its `IPluginDelegateHook::Hook` callbacks. A call goes to the next hook on that function that is
not skipped, or to the game's function if there is none. The same happens when your own detour calls
its original. Preload hooks are never skipped. Declaring features does not change any of this. A call
already inside your detour on another thread finishes it.

By default you need to do nothing. Set `PLUGIN_HANDLES_HOST_DENY` in `PluginInfo::mapFlags` only
when your hooks cannot be skipped, for example two hooks that work as a pair, or a patch that is only
right while a detour runs. With the flag your hooks keep running, and you promise that while the
plugin is turned off nothing they do changes the game:

- every hook checks the plugin's own state: its feature is off, or `IsDeniedByHost` reads 1. It then
  only calls the original and returns its result;
- what the plugin had already changed is undone, and comes back when the server allows it again.

The skip covers only those hooks. Byte patches (`Patch`, `Nop`), direct memory writes, vtable swaps,
hooks made without the loader, your own threads and ticks are all left alone, so undo or stop them
yourself. Ticks and loader events keep firing, which gives you the place to do it.

Because your ticks keep running while your hooks are skipped, hooks that work in pairs (begin and
end, allocate and free, lock and unlock), or a hook that clears something a later tick uses, can
leave your plugin broken. If you have such hooks, set the flag and check your own feature state
inside each hook.

After the server allows the plugin again (or you leave), your hooks may have missed calls. If you
keep state from calls, such as a matched begin and end, read it again or reset it.

A loader older than 83 ignores the flag and never skips hooks. The flag needs no higher declared
interface.

Example: a plugin whose damage hook must keep running. It reads the deny state through the accessor
(see the README, "A newer member only when the loader has it"), so it needs
`PLUGIN_OPTIONAL_INTERFACE` 82 or higher.

```cpp
PLUGIN_EXPORT_HOST_INFO()

static PluginInfo s_pluginInfo = {
    "MyPlugin", "1.0.0", "Your Name", "What this plugin does",
    PLUGIN_DECLARED_INTERFACE, PLUGIN_TARGET_CLIENT,
    PLUGIN_GAME_BUILT_CL,
    PLUGIN_MAP_MIGRATED | PLUGIN_HANDLES_HOST_DENY
};

static bool TurnedOffByServer()
{
    auto isDenied = PluginOptHostDenied(g_self->hooks->Network);
    return isDenied && isDenied(g_self) == 1;   // safe from any thread
}

static float MyDamageDetour(void* target, float amount)
{
    if (TurnedOffByServer())
        return g_originalDamage(target, amount);       // change nothing

    return g_originalDamage(target, amount * 2.0f);
}
```

#### The function table

| Function | Notes |
|----------|-------|
| `Resolve(self, &request)` | **v68, preferred.** Typed and validated -- see above. |
| `ResolveRequired(self, hookName, pattern)` | Main module (the game .exe). Returns 0 on a miss. Equivalent to `Resolve` with `PLUGIN_SCAN_ANY`: uniqueness enforced, no structural check, report labelled unvalidated. |
| `ResolveOptional(self, hookName, pattern)` | Same, labelled `[optional]` in the report. |
| `ResolveRequiredInModule` / `ResolveOptionalInModule` | Scoped to one loaded `HMODULE`. No scan cache (it is keyed on the game's own version). |
| `ResolveRequiredUnique` / `ResolveOptionalUnique` | Several candidate patterns tried in order; the first that resolves to exactly one address wins. `outPatternIndex` (may be null) receives which one did. |
| `FindAllPatternsInMainModule` / `FindAllPatternsInModule` | Raw scans into a caller-owned buffer, for resolving an address in steps. Record nothing on their own, and deliberately see the **live** image -- hooks and all. |
| `FindXrefsToAddress` / `...InModule` / `...InMainModule` | XRef scanning into a caller-owned `PluginXRef[]` (`address`, `isRelative`). Also records nothing. |
| `ReportFailure(self, hookName, detail)` | Record something you worked out yourself -- a vtable slot holding an unexpected value, an offset that failed a sanity check. Refuses the plugin exactly like a missed pattern. |
| `ReportWarning(self, hookName, detail)` | Same, labelled `[optional]`. |
| `HasFailures(self)` | True once anything has missed. Lets you skip the rest of a resolve chain you already know cannot work; does not change the outcome. |

Patterns are IDA-style byte strings where `??` is a wildcard byte.

#### Rule 3 check -- no direct reads of game members

Item 3 of the migration checklist is checked by `tools/rule3-check.mjs`, a source scan. A compiled
member offset is only right for the build it was compiled against: after a game update that
reorders members, the read returns the wrong value and a write corrupts memory. A compiler cannot
see this, so the tool reads the plugin's sources against the Game-SDK headers and flags:

| Kind | What it flags |
|------|---------------|
| `member` | `->m` or `.m` where `m` is declared on a game class or struct (looked up through the base classes) |
| `suspect` | the same on a receiver the scan could not type, when `m` is declared only on game classes |
| `sizeof` | `sizeof`, `alignof` or `offsetof` of a game type |
| `stride` | `TArray`, `TSet`, `TMap` or `TSparseArray` of a game struct held by value |
| `byvalue` | a game struct held, copied or passed by value |
| `overlay` | memory cast to a struct the plugin declares itself |
| `offset` | pointer arithmetic with a hex constant, a hard address, or a named offset constant |

`sizeof`, `stride` and `byvalue` of a struct pass when the plugin lists `SR_SIZE_CHECK(thatStruct)`,
because the loader then checks the size on the running build. Engine classes (CoreUObject, Engine,
UMG, GameplayAbilities, MassEntity and so on) are not flagged; every other package is the game's.

Run it from the plugin's repository:

    node <PluginSDK>/tools/rule3-check.mjs --plugin <Name> --sdk <Game-SDK>/Client/SDK --source <plugin dir>

A plugin that imports `tools\Rule3Check.targets` from its `Shared.props` runs it before compile.
`--mode` is `auto` (default), `enforce` or `report`: in `auto` the findings are warnings until the
plugin defines `PLUGIN_MAP_MIGRATED`, then they fail the build. `--json <file>` writes the result.
Output lines use the MSBuild error format. Exit codes: 0 pass, 3 findings under enforce, 2 bad usage.

**Allow-list.** `tools/rule3-allow.json` lists what is not a violation. Every entry needs a
`reason`: the tool refuses a file with an entry that has none, and warns about an exception that
matches nothing. `enginePackages` names the Dumper-7 packages that are the engine's. `exceptions`
are per site:

    { "plugin": "BetterCheats", "file": "BetterCheats/enemies.cpp", "kind": "offset",
      "what": "base + 0x38", "reason": "UMassEntitySubsystem::EntityManager, a MassEntity engine class" }

`plugin` and `file` (a path suffix) narrow the entry, `kind` is one of the kinds above and `what`
is a substring of the flagged text. A reviewer approves each new entry.

**Fixing a finding.** Request the member by name and read it through the field:

1. Add an `SR_FIELD` (or `SR_BITFIELD`) request and list it in the feature that uses it.
2. Read it with `field.In(object)` instead of `object->Member`.
3. For a stride or a struct held by value, list `SR_SIZE_CHECK(Struct)` in the same feature.
4. For a member that is not reflected, add a native row to the version map.

#### Getting a value added to the shared map

Send us the `Class::Member` list (and the function names) your plugin uses, and we publish the rows
in the version map before your release. The version map goes out on its own, so no loader release is
needed. To send the list, open an issue on this repository.

Until the rows are there, your plugin can carry its own: `plugin_version_map.h` builds your rows from
`version_map.generated.h` into the plugin, and the loader uses its shared row first and your
plugin's row second (see
[Selection](https://github.com/AlienXAXS/StarRupture-ModLoader/blob/main/VersionMap.md#selection)).

Before you send the list, check that the plugin sets its build with `PluginGameBuild.props`
(`PLUGIN_GAME_BUILT_CL`), sets `PLUGIN_MAP_MIGRATED` only once the migration checklist holds, and
passes the [rule 3 check](#rule-3-check----no-direct-reads-of-game-members).

---

### IPluginHooks -- Sub-Interfaces

Starting with v14 the interface is entirely sub-interface based. Access every feature via a named group pointer:

```
hooks->Engine         -- engine lifecycle (init / shutdown / tick)
hooks->World          -- world and level events
hooks->Players        -- player join / leave
hooks->Actors         -- actor lifecycle
hooks->Spawner        -- enemy spawner Before/After hooks
hooks->Hooks          -- low-level hook install / remove / query
hooks->Memory         -- memory patch / nop / read / alloc
hooks->Input          -- keybind subscriptions      (CLIENT ONLY -- null on server)
hooks->UI             -- ImGui panels and widgets   (CLIENT ONLY -- null on server)
hooks->HUD            -- AHUD PostRender callbacks  (CLIENT ONLY -- null on server)
hooks->Network        -- typed client/server packets (SERVER + CLIENT -- null on generic)
hooks->NativePointers -- resolved addresses of every function the modloader hooks internally
hooks->Text           -- FText localization helpers
hooks->NetMode        -- network mode queries        (SERVER + CLIENT -- null on generic)
hooks->ImGuiTextures  -- image/texture loading for ImGui (CLIENT ONLY -- null on server)
hooks->Splash         -- startup splash window feedback (CLIENT ONLY -- null on server)
hooks->HttpServer     -- HTTP route/filter registration  (SERVER ONLY -- null on client)
hooks->Crafting       -- crafting-finished events
hooks->ObjectWalker   -- on-demand GObjects walking and UFunction invocation
hooks->Delegate       -- generic UE5 multicast-delegate hooking
hooks->ObjectProperties -- read/write a UPROPERTY by name (survives SDK re-dumps)
```

**Client-only sub-interfaces (`Input`, `UI`, `HUD`, `ImGuiTextures`, `Splash`) are always `nullptr` on server and generic builds. Server-only (`HttpServer`) is always `nullptr` on client and generic builds. `Network` and `NetMode` are `nullptr` only on generic builds.** Always null-check before use:

```cpp
if (hooks->HUD) {
    hooks->HUD->RegisterOnPostRender(&MyCallback);
}
```

---

#### hooks->Engine

`IPluginEngineEvents` -- engine lifecycle subscriptions.

```cpp
// Called once the engine is up (see the notes below)
void OnEngineInit() { LOG_INFO("Engine ready"); }
hooks->Engine->RegisterOnInit(&OnEngineInit);
hooks->Engine->UnregisterOnInit(&OnEngineInit);  // call in PluginShutdown

// Called when the engine is shutting down
void OnEngineShutdown() { /* flush state */ }
hooks->Engine->RegisterOnShutdown(&OnEngineShutdown);
hooks->Engine->UnregisterOnShutdown(&OnEngineShutdown);

// Called every game-thread tick (UGameEngine::Tick)
void OnTick(float delta) { /* per-frame logic */ }
hooks->Engine->RegisterOnTick(&OnTick);
hooks->Engine->UnregisterOnTick(&OnTick);

// Resolved address of CoreUObject::StaticLoadObject (0 if not found). All builds.
uintptr_t addr = hooks->Engine->GetStaticLoadObjectAddress();
```

**Which thread runs `OnEngineInit`?** Not the game thread. A plugin registers it from `PluginInit`, by which time the engine is already up, so the callback runs at once, inside `RegisterOnInit`, on the loader's init thread. The game's main thread is parked until every plugin has loaded (the loader waits at most 120 seconds, then lets the game go on). `IsGameThread()` is false there. Client and server behave the same.

- Reading UObjects is fine, because the game is not running. Do not wait for the game thread from the callback (for example, blocking on a `PostToGameThread` result): it is parked, so the wait only ends at the timeout.
- Do not keep a UObject pointer from the callback; objects do not survive travel and GC. Look them up again when you need them.
- `GetWorld()` may return null this early (no viewport yet, and none on a dedicated server). Check it.
- If the loader could not hook engine init, the callback fires later instead, on the game thread, during world start.

**Am I on the game thread? (v72)** `IsGameThread()` is true when the caller is on the game thread, the only thread where UObjects may be touched. Use it in code that more than one thread can reach, such as a helper called from both a tick and a render callback:

```cpp
static void ApplySpeedNow(void* /*context*/) { /* UObject access is safe here */ }

static void ApplySpeed()
{
    if (hooks->Engine->IsGameThread())
        ApplySpeedNow(nullptr);
    else
        hooks->Engine->PostToGameThread(&ApplySpeedNow, nullptr);
}
```

- The game thread is the one that runs the engine tick, so the answer is false on every thread until the first tick, the game thread included. A `PluginInit` at startup therefore reads false; one run by the overlay's RELOAD runs on the game thread after that tick and reads true.
- Read false as "post it or wait", never as "this is a worker thread". Posting is always safe.
- Any thread may call it. It is a thread-id compare: no lock, no allocation.
- The slot is filled by every v72 loader, client and server.

---

#### hooks->World

`IPluginWorldEvents` -- world and level lifecycle subscriptions.

```cpp
// Called when ChimeraMain world begins play (main game world only)
void OnWorldBeginPlay(SDK::UWorld* world) { /* ... */ }
hooks->World->RegisterOnWorldBeginPlay(&OnWorldBeginPlay);
hooks->World->UnregisterOnWorldBeginPlay(&OnWorldBeginPlay);

// Called when ANY world begins play; worldName is a plain C string
void OnAnyWorldBeginPlay(SDK::UWorld* world, const char* worldName) {
    LOG_INFO("World: %s", worldName);
}
hooks->World->RegisterOnAnyWorldBeginPlay(&OnAnyWorldBeginPlay);
hooks->World->UnregisterOnAnyWorldBeginPlay(&OnAnyWorldBeginPlay);

// Called when UCrMassSaveSubsystem::OnSaveLoaded fires (save fully loaded)
void OnSaveLoaded() { /* read save-dependent state */ }
hooks->World->RegisterOnSaveLoaded(&OnSaveLoaded);
hooks->World->UnregisterOnSaveLoaded(&OnSaveLoaded);

// Called when UCrExperienceManagerComponent::OnExperienceLoadComplete fires
void OnExperienceLoadComplete() { /* game mode fully loaded */ }
hooks->World->RegisterOnExperienceLoadComplete(&OnExperienceLoadComplete);
hooks->World->UnregisterOnExperienceLoadComplete(&OnExperienceLoadComplete);
```

---

#### hooks->Players

`IPluginPlayerEvents` -- player join and leave events (server-side).

```cpp
// Called when ACrGameModeBase::PostLogin fires (player fully connected)
void OnPlayerJoined(void* playerController) {
    // Cast to SDK::ACrPlayerController* if needed
}
hooks->Players->RegisterOnPlayerJoined(&OnPlayerJoined);
hooks->Players->UnregisterOnPlayerJoined(&OnPlayerJoined);

// Called when ACrGameModeBase::Logout fires (player about to disconnect)
// The controller is still valid at callback time.
void OnPlayerLeft(void* exitingController) { /* ... */ }
hooks->Players->RegisterOnPlayerLeft(&OnPlayerLeft);
hooks->Players->UnregisterOnPlayerLeft(&OnPlayerLeft);
```

---

#### hooks->Actors

`IPluginActorEvents` -- actor lifecycle events.

```cpp
// Called when any AActor::BeginPlay fires
void OnActorBeginPlay(void* actor) {
    // Cast to SDK::AActor* or a more derived type as needed
}
hooks->Actors->RegisterOnActorBeginPlay(&OnActorBeginPlay);
hooks->Actors->UnregisterOnActorBeginPlay(&OnActorBeginPlay);
```

---

#### hooks->Spawner

`IPluginSpawnerHooks` -- Before/After hooks for enemy spawner functions.

**Before callbacks return `bool`. Returning `true` cancels the operation and suppresses the original call and all After callbacks.**

```cpp
// AAbstractMassEnemySpawner::ActivateSpawner(bool bDisableAggroLock)
bool OnBeforeActivate(void* spawner, bool bDisableAggroLock) {
    return false; // return true to cancel
}
void OnAfterActivate(void* spawner, bool bDisableAggroLock) { /* fires if not cancelled */ }
hooks->Spawner->RegisterOnBeforeActivate(&OnBeforeActivate);
hooks->Spawner->RegisterOnAfterActivate(&OnAfterActivate);
hooks->Spawner->UnregisterOnBeforeActivate(&OnBeforeActivate);
hooks->Spawner->UnregisterOnAfterActivate(&OnAfterActivate);

// AAbstractMassEnemySpawner::DeactivateSpawner(bool bPermanently)
bool OnBeforeDeactivate(void* spawner, bool bPermanently) { return false; }
void OnAfterDeactivate(void* spawner, bool bPermanently)  { }
hooks->Spawner->RegisterOnBeforeDeactivate(&OnBeforeDeactivate);
hooks->Spawner->RegisterOnAfterDeactivate(&OnAfterDeactivate);
hooks->Spawner->UnregisterOnBeforeDeactivate(&OnBeforeDeactivate);
hooks->Spawner->UnregisterOnAfterDeactivate(&OnAfterDeactivate);

// AMassSpawner::DoSpawning()
bool OnBeforeDoSpawning(void* spawner) { return false; }
void OnAfterDoSpawning(void* spawner)  { }
hooks->Spawner->RegisterOnBeforeDoSpawning(&OnBeforeDoSpawning);
hooks->Spawner->RegisterOnAfterDoSpawning(&OnAfterDoSpawning);
hooks->Spawner->UnregisterOnBeforeDoSpawning(&OnBeforeDoSpawning);
hooks->Spawner->UnregisterOnAfterDoSpawning(&OnAfterDoSpawning);
```

---

#### hooks->Hooks

`IPluginHookUtils` -- low-level function hook install, remove, and query.

```cpp
typedef void(__fastcall* MyFunc_t)(void* thisPtr, int param);
static MyFunc_t  g_original = nullptr;
static HookHandle g_hook    = nullptr;

void __fastcall MyDetour(void* thisPtr, int param) {
    LOG_DEBUG("Called: param=%d", param);
    if (g_original) g_original(thisPtr, param);
}

// Install in PluginInit
g_hook = hooks->Hooks->Install(targetAddress, (void*)&MyDetour, (void**)&g_original);

// Query
bool active = hooks->Hooks->IsInstalled(g_hook);

// Remove in PluginShutdown
hooks->Hooks->Remove(g_hook);
g_hook     = nullptr;
g_original = nullptr;
```

**Several owners can hook one address (v68).** You do not have to check whether the loader or
another plugin got there first. The loader keeps one real detour per address and splices every
owner onto a chain:

```
target -> loader's hook -> ModA's hook -> your hook -> the real function
```

Links run in install order and the `original` you are handed calls the next one, so everybody's
detour runs. Before v68 a second `Install` on an address silently corrupted the first one: it read
the existing JMP stub as if it were the function prologue and copied its 8-byte address literal
into a trampoline as though it were code.

Three things follow:

- **Your `original` is a loader-owned thunk, not the game function.** Call it. Do not compare it
  against an address, read bytes through it, or assume it is stable storage -- it gets rewired when
  a link in front of yours is removed.
- **If you do not call your `original`, nothing behind you runs.** Fine when deliberate, confusing
  otherwise. `hooks` in the console prints every hooked address and its owners in call order.
- **`Remove` only removes you.** The original bytes are restored when the *last* link on that
  address goes, so unhooking never disturbs anyone else.

This applies to `hooks->Hooks->Install` specifically. A plugin that writes its own detour with its
own trampoline code bypasses the loader entirely and gets none of it -- including the protection,
so it will corrupt any loader hook on the same address exactly as before.

---

#### hooks->Memory

`IPluginMemoryUtils` -- memory patch, nop, read, and engine allocator.

```cpp
// Patch bytes at an address
uint8_t patch[] = { 0x90, 0x90 };
hooks->Memory->Patch(address, patch, 2);

// NOP a range
hooks->Memory->Nop(address, 5);

// Read memory safely
uint8_t buf[16];
hooks->Memory->Read(address, buf, sizeof(buf));

// Engine allocator (FMemory::Malloc / Free) -- use for FString / engine-owned memory
if (hooks->Memory->IsAllocatorAvailable()) {
    void* mem = hooks->Memory->Alloc(256, 16); // count=256 bytes, alignment=16
    // write engine-compatible data into mem
    hooks->Memory->Free(mem);
}
```

---

#### hooks->Input

`IPluginInputEvents` -- keybind and mouse wheel subscriptions. **Client builds only. Always null-check.**

```cpp
if (!hooks->Input) return; // not a client build

// By enum (EModKey)
void OnF1Pressed(EModKey key, EModKeyEvent event) {
    LOG_INFO("F1 pressed");
}
hooks->Input->RegisterKeybind(EModKey::F1, EModKeyEvent::Pressed, &OnF1Pressed);
hooks->Input->UnregisterKeybind(EModKey::F1, EModKeyEvent::Pressed, &OnF1Pressed);

// By UE key name string (case-insensitive). Accepts combo strings too --
// modifier tokens are case-insensitive, joined with '+'.
hooks->Input->RegisterKeybindByName("LeftShift", EModKeyEvent::Released, &OnShiftReleased);
hooks->Input->UnregisterKeybindByName("LeftShift", EModKeyEvent::Released, &OnShiftReleased);
hooks->Input->RegisterKeybindByName("Ctrl+Shift+F5", EModKeyEvent::Pressed, &OnComboPressed);
hooks->Input->UnregisterKeybindByName("Ctrl+Shift+F5", EModKeyEvent::Pressed, &OnComboPressed);
```

Available enum values include F1-F12, A-Z, digit keys, navigation, modifier keys, numpad, and mouse buttons. See `EModKey` in `plugin_interface.h` for the full list.

Keybinds registered via `RegisterKeybindByName` are tracked by the modloader and automatically re-registered if the user rebinds them in the plugin config UI.

**Advanced: explicit modifier mask (v28).** Use `RegisterKeybindCombo` only when you need the modifier mask passed back at fire time; most plugins should use `RegisterKeybindByName` instead.

```cpp
void OnComboFired(EModKey key, EModKeyModifiers mods, EModKeyEvent event) {
    if (mods & EModKeyMod_Ctrl) { /* ... */ }
}
hooks->Input->RegisterKeybindCombo(EModKey::F5, EModKeyMod_Ctrl, EModKeyEvent::Pressed, &OnComboFired);
hooks->Input->UnregisterKeybindCombo(EModKey::F5, EModKeyMod_Ctrl, EModKeyEvent::Pressed, &OnComboFired);
```

**Mouse wheel (v70).** Keybinds have no wheel keys, and `IModLoaderImGui::GetMouseWheel` only reads non-zero while a ModLoader window has the cursor. For the wheel during normal gameplay, register a wheel handler. Return `true` to consume the event so the game never sees it:

```cpp
static bool OnWheel(const PluginMouseWheelEvent* ev, void* /*userData*/)
{
    // Ctrl+wheel zooms our map; everything else goes to the game.
    if (!(ev->modifiers & PluginWheelMod_Ctrl) || ev->delta == 0.0f)
        return false;

    g_zoom += ev->delta * 0.1f;   // one notch = 1.0; rawDelta has the unscaled value
    return true;
}

// In PluginInit:
if (hooks->Input)
    hooks->Input->RegisterMouseWheel(OnWheel, nullptr);

// In PluginShutdown:
if (hooks->Input)
    hooks->Input->UnregisterMouseWheel(OnWheel, nullptr);
```

`PluginMouseWheelEvent` fields:

| Field | Meaning |
|-------|---------|
| `size` | `sizeof(PluginMouseWheelEvent)` as the loader built it. Fields may be appended later; check it before reading one newer than the header you built against. |
| `rawDelta` / `rawDeltaH` | Signed raw delta from `WM_MOUSEWHEEL` / `WM_MOUSEHWHEEL`. Notched wheels give multiples of 120; touchpads and free-spinning wheels give smaller values, so accumulate rather than assuming 120. Vertical positive = rotated away from the user; horizontal positive = right. |
| `delta` / `deltaH` | The same values divided by 120 (one notch = 1.0, the unit ImGui uses). |
| `modifiers` | `PluginWheelModifiers` bits held when the message was generated. These are **sided** (`PluginWheelMod_LeftCtrl`, `..._RightAlt`, ...), unlike `EModKeyModifiers`; the un-sided `PluginWheelMod_Ctrl` / `_Shift` / `_Alt` / `_Win` masks match either side. |
| `screenX` / `screenY` | Cursor position in screen coordinates, from the message. |
| `uiCapturing` | `true` while a ModLoader/plugin window has exclusive input capture. The return value is then ignored and ImGui scrolls as normal; the event is delivered only so a handler can track state. |

- Exactly one axis is non-zero per event -- Windows sends vertical and horizontal as separate messages.
- Handlers run on the game thread (the thread pumping the game window's messages), in registration order. The first to return `true` stops the chain: the game does not receive the event and later handlers are not called.
- `(callback, userData)` is the registration's identity: registering the same pair twice is ignored, and `UnregisterMouseWheel` takes the same pair.
- Registrations are dropped automatically when the plugin is unloaded or reloaded, so a stale handler cannot be called. Unregister in `PluginShutdown` anyway.

**Is a key held? (v72)** Keybinds fire on a press or a release. For "while held" behaviour, such as moving a camera while a key is down, poll `IsKeyHeld` from your tick instead of calling `GetAsyncKeyState` and keeping your own key-name table:

```cpp
static void OnTick(float dt)
{
    if (!hooks->Input) return;                     // not a client build
    if (hooks->Input->IsKeyHeld(g_config.forwardKey))   // e.g. "W", "Shift+W", "ThumbMouseButton"
        MoveCamera(dt);
}
```

- The name is read exactly as `RegisterKeybindByName` reads it: a key from the keybind table (`EModKey`'s names, case-insensitive), optionally with `Ctrl`, `Shift` and `Alt` joined by `+`. A string from a `Keybind` config entry works as it is. It names one key: with two, the last one wins (`"W+K"` reads as K).
- Modifiers follow the keybind callbacks' rule. A name with modifiers needs exactly those held: `"Shift+K"` is false while Ctrl is down as well. A name without any ignores them: `"W"` stays true while Shift is held to sprint.
- False while the game window does not have focus (alt-tabbed out, another window in front), while there is no game window to check (before the overlay's first frame, or all session with `[UI] Enabled=0`), and for a name with no key the table knows. Like `RegisterKeybindByName`, the parser skips a token it does not know (`"Ctlr+K"` reads as K), so check a name you build yourself.
- Text fields follow the callbacks' rule too. A key pressed while a text field has focus (chat, a save name, an input box in an overlay panel) reads as not held until it is released, so typing "wasd" into chat does not move your camera. A key already held when the field took focus stays held. Escape, mouse buttons and the keys the loader's own windows exempt (the console's key while the console is open) are never held back, and with `[Input] SuppressKeybindsWhileTyping=0` in the loader's ini nothing is. The loader sees such a press once a call has named the key or a plugin has bound it, so poll your keys from the first tick rather than only once something else happens.
- Apart from that, other plugins' keybinds do not change the answer, and mouse buttons are the logical ones when the player has swapped them, as the callbacks see them.
- Any thread may call it, and it allocates nothing. It reads the keyboard as Windows reports it, so a value can change between two calls in one tick.

---

#### hooks->UI

`IPluginUIEvents` -- ImGui panel and widget registration. **Client builds only. Always null-check.**

All ImGui drawing is done through the `IModLoaderImGui` function table passed to your render callback. Do not call `ImGui::` directly from plugins. `IModLoaderImGui` covers well over 150 functions (text, inputs, sliders/drags, tables, tabs, popups, tooltips, clip rects, mouse/item state queries, color utilities, and more) -- this guide only shows representative usage; see `IModLoaderImGui` in `plugin_interface.h` for the full, append-only list.

**Panels** appear as buttons in the ModLoader Config tab and open a floating window when clicked:

```cpp
static PanelHandle g_panel = nullptr;

void RenderMyPanel(IModLoaderImGui* imgui) {
    char buf[32];
    snprintf(buf, sizeof(buf), "Value: %d", g_someValue);
    imgui->Text(buf);
    if (imgui->Button("Do thing")) { /* ... */ }
}

// Register in PluginInit
if (hooks->UI) {
    static PluginPanelDesc desc = { "My Plugin", "My Plugin Panel", &RenderMyPanel };
    g_panel = hooks->UI->RegisterPanel(&desc);
}

// Programmatically open/close
if (g_panel) {
    hooks->UI->SetPanelOpen(g_panel);
    hooks->UI->SetPanelClose(g_panel);
}

// Unregister in PluginShutdown
if (hooks->UI && g_panel) {
    hooks->UI->UnregisterPanel(g_panel);
    g_panel = nullptr;
}
```

**Title-bar buttons and collapse (v75).** `PluginPanelDesc::titleBarFn` is an optional callback the loader runs inside the title bar it draws for the panel, right after the title text, so the plugin can put its own small buttons there. The cursor is already on the title line: draw with the usual `SameLine`, and ids are scoped to the title bar, so a label may repeat one used in `renderFn`. It also runs while the panel is collapsed. `IPluginUIEvents::IsPanelCollapsed` and `SetPanelCollapsed` collapse a panel to its title bar (it keeps its width and does not call `renderFn`); expanding restores the size it had. The loader does not save the collapsed state, so a plugin that wants it kept saves it in its own config and calls `SetPanelCollapsed` after `RegisterPanel`.

```cpp
static void DrawTitleBarButtons(IModLoaderImGui* imgui) {
    imgui->SameLine(0, -1);
    if (imgui->SmallButton(g_collapsed ? "+" : "-")) {
        g_collapsed = !g_collapsed;
        hooks->UI->SetPanelCollapsed(g_panel, g_collapsed);
    }
}

static PluginPanelDesc desc = { "My Plugin", "My Plugin Panel", &RenderMyPanel, &DrawTitleBarButtons };
```

The loader reads `titleBarFn` only from a plugin that declares interface 75 or later, so a plugin built before leaves the field out and is never read past its end. The header hides `titleBarFn` while `PLUGIN_NEEDS_INTERFACE` is below 75, so a plugin that sets it must declare 75. A v74 loader refuses a v75 plugin.

**Widgets** are always-on ImGui windows rendered every frame regardless of whether the modloader window is open:

```cpp
static WidgetHandle g_widget = nullptr;

void RenderMyWidget(IModLoaderImGui* imgui) {
    imgui->Text("Always visible overlay");
}

// Register in PluginInit. windowHints is optional (nullptr = no size/position
// hint); when set, lets you pin the widget's size/position and OR in extra
// ImGuiWindowFlags (PluginWindowFlags_NoTitleBar, _NoResize, _NoMove,
// _NoScrollbar, _NoBackground, _NoSavedSettings, _NoMouseInputs).
if (hooks->UI) {
    static PluginWindowHints hints = {
        300.0f, 150.0f,  // width, height (0 = no size hint)
        -1.0f, -1.0f,    // pos_x, pos_y (-1 = skip positioning)
        0.0f, 0.0f,      // pivot_x, pivot_y
        1, 1,            // size_cond, pos_cond (0 = Always, 1 = FirstUseEver)
        PluginWindowFlags_NoTitleBar | PluginWindowFlags_NoResize
    };
    static PluginWidgetDesc wdesc = { "MyPlugin_Widget", &RenderMyWidget, &hints };
    g_widget = hooks->UI->RegisterWidget(&wdesc);
}

// Show/hide (e.g. in response to a keybind)
if (hooks->UI && g_widget) {
    hooks->UI->SetWidgetVisible(g_widget, true);
    hooks->UI->SetWidgetVisible(g_widget, false);
}

// Unregister in PluginShutdown
if (hooks->UI && g_widget) {
    hooks->UI->UnregisterWidget(g_widget);
    g_widget = nullptr;
}
```

**Mouse over the game's menus.** Over the Escape menu and the game's other cursor screens a widget is click-through by default, and `PluginWindowFlags_PauseMenuMouseInputs` makes it take the mouse everywhere it is drawn. From v75, `PluginWindowFlags_MenuMouseWhereUncovered` (in `extra_window_flags`) makes it take the mouse only where no widget of the game's menu is under the cursor: the menu's buttons stay clickable under the widget and the rest of the widget stays usable. The loader asks the game once per tick, so the answer can be a frame old. `PauseMenuMouseInputs` wins when both are set. A loader older than v75 ignores the bit and the widget stays click-through there.

**Config change notifications** let your plugin react when the user edits values in the modloader UI:

```cpp
void OnConfigChanged(const char* section, const char* key, const char* newValue) {
    LOG_INFO("Config changed: [%s] %s = %s", section, key, newValue);
}
if (hooks->UI) {
    hooks->UI->RegisterOnConfigChanged(g_self, &OnConfigChanged);
}
// In PluginShutdown:
if (hooks->UI) {
    hooks->UI->UnregisterOnConfigChanged(g_self, &OnConfigChanged);
}
```

> **Breaking change in v49.** Both functions gained a leading `const IPluginSelf* self` parameter, matching the self-first convention already used by `IPluginLogger` and `IPluginConfig`. Pass the same pointer you received in `PluginInit`. The modloader uses it to scope the notification, so your callback now fires only for edits to **your own** config file instead of receiving every plugin's config changes. Plugins written against v48 or earlier will not compile against this header until the argument is added.

**Panel-closed notifications (v43)** fire whenever a panel window is closed, via the ImGui titlebar X button or via `SetPanelClose`:

```cpp
void OnPanelClosed(PanelHandle handle) {
    if (handle == g_panel) { /* react to the user closing it */ }
}
if (hooks->UI) {
    hooks->UI->RegisterOnPanelWindowClosed(&OnPanelClosed);
}
// In PluginShutdown:
if (hooks->UI) {
    hooks->UI->UnregisterOnPanelWindowClosed(&OnPanelClosed);
}
```

**Input capture (v43)** lets a plugin suppress game mouse/keyboard input the same way an open panel/modloader window does -- useful for plugins driving their own UI via `RegisterWidget`, which doesn't trigger capture on its own. Reference-counted across all plugins via opaque tokens:

```cpp
static void* g_inputToken = nullptr;

// Acquire while your widget needs exclusive input (e.g. a text field has focus)
if (hooks->UI) {
    g_inputToken = hooks->UI->AcquireInputCapture();
}

// Release when no longer needed -- ALWAYS release in PluginShutdown too,
// a leaked token permanently suppresses input until the modloader restarts.
if (hooks->UI && g_inputToken) {
    hooks->UI->ReleaseInputCapture(g_inputToken);
    g_inputToken = nullptr;
}
```

**Cooperative input passthrough (v51)** is the other half of that pair. `AcquireInputCapture` is all-or-nothing: while a token is held the game gets no mouse or keyboard input at all. That is right for a modal settings window and wrong for an always-on widget UI the player is supposed to keep playing underneath -- a timeline editor, a build planner, an overlay with draggable handles. Those freeze the player out until the window closes.

A **passthrough** token puts the modloader in cooperative mode instead. ImGui still receives every message and still draws and owns the cursor, but the game is only cut out of the input classes ImGui actually wants that frame:

| Input | Reaches the game in cooperative mode? |
|---|---|
| Mouse, cursor over an ImGui window or dragging a widget | No (`io.WantCaptureMouse`) |
| Mouse, cursor over the world | Yes |
| Keyboard, an ImGui text field has focus | No (`io.WantCaptureKeyboard` / `WantTextInput`) |
| Keyboard, nothing focused | Yes |
| `WM_INPUT` raw mouse deltas (UE5 camera look) | Yes, unless the cursor is over an ImGui window |

```cpp
static void* g_passthroughToken = nullptr;

// Acquire when your always-on UI appears
if (hooks->UI) {
    g_passthroughToken = hooks->UI->AcquireInputPassthrough();
}

// Release when it goes away -- and always in PluginShutdown
if (hooks->UI && g_passthroughToken) {
    hooks->UI->ReleaseInputPassthrough(g_passthroughToken);
    g_passthroughToken = nullptr;
}
```

Exclusive capture always wins. While the modloader window, any plugin panel, or any `AcquireInputCapture` token is active, passthrough tokens have no effect and everything behaves exactly as it did before v51. Tokens are reference-counted across all plugins just like capture tokens, and a leaked one keeps the cursor visible until the modloader restarts.

**Direct draw lists (v48)** give you `ImDrawList`-level drawing from inside a panel or widget callback, for anything the widget API can't express -- custom gauges, minimap overlays, connector lines between widgets, full-screen HUD annotations.

Three lists are available on the `IModLoaderImGui` table passed to your render callback:

| Function | Draws |
|----------|-------|
| `GetWindowDrawList()` | Into the current window, clipped to it and ordered with its widgets |
| `GetBackgroundDrawList()` | Behind every ImGui window, full viewport |
| `GetForegroundDrawList()` | In front of every ImGui window, full viewport |

```cpp
void MyPanelRender(IModLoaderImGui* ui) {
    PluginDrawList dl = ui->GetForegroundDrawList();

    // Colors are packed ImU32 (0xAABBGGRR) -- build them with the helpers
    // rather than hand-packing.
    unsigned int red = ui->GetColorU32FromVec4(1.0f, 0.0f, 0.0f, 1.0f);

    ui->DL_AddLine(dl, 100.0f, 100.0f, 400.0f, 300.0f, red, 2.0f);
    ui->DL_AddCircleFilled(dl, 250.0f, 200.0f, 30.0f, red, 32);
    ui->DL_AddText(dl, 100.0f, 80.0f, red, "Overlay");
}
```

The handle is **valid for the current frame only** -- never cache a `PluginDrawList` across frames or hand it to another thread.

The full surface, all prefixed `DL_`:

- **Shapes** -- `AddLine`, `AddRect`, `AddRectFilled`, `AddRectFilledMultiColor`, `AddQuad(Filled)`, `AddTriangle(Filled)`, `AddCircle(Filled)`, `AddNgon(Filled)`, `AddEllipse(Filled)`
- **Text** -- `AddText`, `AddTextSized`
- **Curves and polys** -- `AddPolyline`, `AddConvexPolyFilled`, `AddBezierCubic`, `AddBezierQuadratic`
- **Images** -- `AddImage`, `AddImageQuad`, `AddImageRounded`, taking the same `PluginTextureHandle` you get from [`hooks->ImGuiTextures`](#hooks-imguitextures)
- **Path builder** -- `PathClear`, `PathLineTo`, `PathArcTo`, `PathArcToFast`, `PathEllipticalArcTo`, `PathBezierCubicCurveTo`, `PathBezierQuadraticCurveTo`, `PathRect`, then emit with `PathFillConvex` or `PathStroke`
- **Clipping** -- `PushClipRect`, `PushClipRectFullScreen`, `PopClipRect`, `GetClipRectMin`, `GetClipRectMax` (a per-draw-list stack, separate from the window-level `PushClipRect` on `IModLoaderImGui` itself)

Point arrays (`DL_AddPolyline`, `DL_AddConvexPolyFilled`) take a flat `const float*` of interleaved x,y pairs plus a point count, so no ImGui types cross the DLL boundary.

**Bulk textured triangles (v78).** `DL_AddTexturedTriangles` submits indexed triangles using `PluginDrawVertex` (`pos_x`, `pos_y`, `uv_x`, `uv_y`, packed `0xAABBGGRR` color), `PluginDrawIndex` (fixed 16-bit), and `PluginDrawResult`. Indices are zero-based and local to the batch; split batches above 65,535 vertices. `index_count` must be nonzero and divisible by three. The draw list's vertex and index buffers together have a cumulative 16 MiB limit, including existing data and the incoming batch. The texture must be a live handle from `IPluginImages::Get` or `IPluginImGuiTextures`. The input arrays are consumed synchronously and are not retained. Call only from a render callback, never `Tick`; declare interface 78 to use this function.

---

#### hooks->HUD

`IPluginHUDEvents` -- HUD PostRender callbacks and HUD-related function addresses. **Client builds only. Always null-check.**

```cpp
if (!hooks->HUD) return;

// Per-frame callback fired after AHUD::PostRender
// The engine draws its own HUD before your callback fires.
void OnHUDPostRender(void* hud) {
    // Cast hud to SDK::AHUD* if you have the client SDK headers
    // Draw overlays here using the SDK or raw canvas calls
}
hooks->HUD->RegisterOnPostRender(&OnHUDPostRender);
hooks->HUD->UnregisterOnPostRender(&OnHUDPostRender); // call in PluginShutdown

// Resolved address of UCrMapManuSubsystem::GatherPlayersData, or 0 if not found.
// Cast and call with the subsystem instance to force a player data refresh.
uintptr_t gatherAddr = hooks->HUD->GetGatherPlayersDataAddress();
```

---

#### hooks->HUD->DebugDraw

`IPluginDebugDraw` (v50) -- **in-world 3D debug drawing**. Reached through the HUD interface, so the same **client-only, always null-check** rule applies to `hooks->HUD`.

**Why this exists.** Every `UKismetSystemLibrary::DrawDebug*` node is dead on the shipping game. `ENABLE_DRAW_DEBUG` is compiled to 0, so all sixteen implementations became empty bodies and the linker dropped them -- what survives is only the `exec` thunk, which parses its parameters off the stack and returns without drawing anything. The `DrawDebugType` pin on the trace nodes is inert for the same reason. The *renderer* underneath is untouched, though, so this interface rebuilds the same geometry and feeds it to the engine's own line batchers.

**Threading: call it from wherever you like.** The batchers are UObjects and can only be touched on the game thread, but you don't have to arrange that -- your arguments are copied up front and the draw either runs inline or defers by one frame. This matters because ImGui panel and widget callbacks run on the *render* thread, which is the most natural place to want to draw something.

```cpp
if (!hooks->HUD || !hooks->HUD->DebugDraw) return;
auto* dd = hooks->HUD->DebugDraw;

// Resolves the native on first call; false means drawing is unavailable
// on this build and every Draw* below is a silent no-op.
if (!dd->IsAvailable()) {
    LOG_WARN("In-world debug drawing unavailable");
    return;
}

PluginDebugDrawStyle style = {};
style.color       = { 0.0f, 1.0f, 0.0f, 1.0f };  // linear RGBA, 0..1
style.duration    = 5.0f;                        // seconds; <= 0 = one frame
style.thickness   = 2.0f;                        // 0 = thin lines
style.bPersistent = false;                       // true = until FlushPersistentLines
style.bForeground = false;                       // true = draw through geometry

PluginDebugVector a = { 0.0, 0.0, 0.0 };
PluginDebugVector b = { 0.0, 0.0, 500.0 };
dd->DrawLine(&a, &b, &style);

PluginDebugVector center = { 1000.0, 2000.0, 300.0 };
dd->DrawSphere(&center, 150.0f, 16, &style);

PluginDebugRotator rot = { 0.0, 45.0, 0.0 };     // pitch, yaw, roll in degrees
PluginDebugVector  ext = { 100.0, 100.0, 100.0 };
dd->DrawBox(&center, &ext, &rot, &style);
```

##### Per-frame vs retained -- pick one, don't mix

The engine keeps four line batchers. Two are emptied wholesale at the end of every frame by `UGameViewportClient::Draw`; the other two are not, and hold their contents until a lifetime expires or something flushes them. Your `style` decides which pair you land in:

| Style | Behaviour |
|-------|-----------|
| `duration <= 0` **and** `bPersistent = false` | **Per-frame.** Wiped at the end of the frame -- call it again next frame or it vanishes. |
| `duration > 0` | **Retained.** One call; the engine keeps drawing it until the duration runs out. |
| `bPersistent = true` | **Retained indefinitely.** One call; stays until `FlushPersistentLines()`. |

**For anything that moves, use per-frame drawing.** There is no update or delete call and you don't need one -- draw it again at its new position each frame and the flush disposes of the old one for you. This is exactly what the per-frame batchers exist for:

```cpp
// Per-frame: a line that follows a moving target.
// Just redraw it every tick -- no cleanup, no handle to track.
void OnTick(float delta) {
    auto* hooks = GetHooks();
    if (!hooks->HUD || !hooks->HUD->DebugDraw) return;

    PluginDebugDrawStyle style = {};
    style.color     = { 1.0f, 0.0f, 0.0f, 1.0f };
    style.thickness = 2.0f;
    style.duration  = 0.0f;     // <= 0 -- this frame only
    // bPersistent stays false

    PluginDebugVector from = GetPlayerPos();
    PluginDebugVector to   = GetTargetPos();
    hooks->HUD->DebugDraw->DrawLine(&from, &to, &style);
}
hooks->Engine->RegisterOnTick(&OnTick);   // Unregister in PluginShutdown
```

**For anything static, draw it once.** Re-submitting a stationary marker every frame is wasted work:

```cpp
// Retained: a marker dropped once, when something happens.
void OnObjectiveFound(PluginDebugVector location) {
    auto* hooks = GetHooks();
    if (!hooks->HUD || !hooks->HUD->DebugDraw) return;

    PluginDebugDrawStyle style = {};
    style.color       = { 0.0f, 1.0f, 0.0f, 1.0f };
    style.thickness   = 3.0f;
    style.bPersistent = true;   // or: style.duration = 30.0f; to self-expire

    hooks->HUD->DebugDraw->DrawSphere(&location, 150.0f, 16, &style);
}
```

> **The one real trap:** calling a *retained* draw every frame accumulates geometry. `style.duration = 5.0f` inside a tick callback leaves you with ~300 overlapping copies at 60fps, each counting down independently. If you draw from a per-frame callback, `duration` must be `<= 0` and `bPersistent` must be `false`.

`FlushPersistentLines()` clears the retained batchers -- but it clears **every** plugin's persistent lines, not just yours. Prefer a finite `duration` over `bPersistent` unless you really do want to own the cleanup.

**Cost.** Each `Draw*` call is exactly one native `DrawLines` call -- the whole primitive is accumulated first, so a 16-segment `DrawSphere` is a single ~512-line append rather than 512 calls. Render-state invalidation coalesces as well, so N calls in a frame queue one proxy rebuild, not N. Per-frame drawing is comfortable at sane volumes; just remember a sphere is ~512 lines and you pay for it on every frame you redraw it.

**Available primitives:**

| Function | Notes |
|----------|-------|
| `DrawLine` | |
| `DrawPoint` | Drawn as a three-axis cross (the engine's point batch has no reachable entry point) |
| `DrawCircle` | Lies in the plane spanned by the `yAxis`/`zAxis` you pass; both normalised internally |
| `DrawSphere` | |
| `DrawBox` | |
| `DrawCapsule` | |
| `DrawCylinder` | |
| `DrawConeInDegrees` | Width/height angles in degrees, like the Blueprint node |
| `DrawArrow` | |
| `DrawCoordinateSystem` | Axes are fixed red/green/blue, so `style->color` is ignored |
| `DrawPlane` | Outline + both diagonals rather than a filled quad |
| `DrawFrustum` | Takes a `PluginDebugTransform` |
| `DrawCamera` | Pass an `SDK::ACameraActor*`; reads its transform and its camera component's FOV |
| `DrawCameraAt` | Same geometry from an explicit location/rotation/FOV, no actor lookup |
| `DrawString` | Canvas-space text pinned to a world location; trailing `fontScale` sets the size |
| `DrawFloatHistoryTransform` / `DrawFloatHistoryLocation` | Graph of a sample array; frame + polyline |
| `FlushPersistentLines` | Clears both persistent batchers |
| `ClearAllStrings` | Clears world-anchored debug strings |

**Lifetime rules differ between lines and strings -- this catches people out.** The line batcher treats any lifetime `<= 0` as "never expires". The HUD text path does not: `AHUD::DrawDebugTextList` guards its countdown with `if (-1.0 != TimeRemaining)`, so **only exactly `-1.0f`** means permanent, and passing `0` makes the text vanish on the very next HUD render.

```cpp
PluginDebugVector at    = { 1000.0, 2000.0, 450.0 };
PluginDebugColor  white = { 1.0f, 1.0f, 1.0f, 1.0f };

//              location  text          baseActor  color   duration  fontScale
dd->DrawString(&at, "Objective", nullptr, &white,   10.0f,    1.0f);  // 10 seconds
dd->DrawString(&at, "Objective", nullptr, &white,   -1.0f,    1.0f);  // permanent
dd->DrawString(&at, "Objective", nullptr, &white,   -1.0f,    2.0f);  // twice the size
```

**Text size.** The trailing `fontScale` is a direct multiplier -- the engine assigns it straight to the canvas text item's scale, with no distance falloff and no clamping, so `2.0f` is exactly twice the size whether the text is 5m or 500m away. `1.0f` is the default (the engine's small font at native size), and anything `<= 0` is treated as `1.0f` so a zeroed struct can't render invisible text. The typeface itself is fixed to the engine's small font and isn't selectable.

Because the size is range-independent, text on a distant object stays small on screen. If you want it legible at distance, scale it yourself against the camera distance:

```cpp
float dist  = DistanceToCamera(at);
float scale = 1.0f + (dist / 5000.0f);   // tune to taste
dd->DrawString(&at, "Objective", nullptr, &white, 0.0f, scale);
```

Debug strings are independent of the line batchers -- `FlushPersistentLines` does not clear them, `ClearAllStrings` does.

**Ownership.** Nothing you pass is retained after the call returns, including the `PluginDebugFloatHistory` sample array, which is deep-copied. The exception is actor pointers (`DrawCamera`'s camera actor and `DrawString`'s base actor) -- those pass straight through and must stay valid for the frame.

**Frozen structs.** `PluginDebugVector`, `PluginDebugRotator`, `PluginDebugColor`, `PluginDebugPlane`, `PluginDebugTransform`, `PluginDebugFloatHistory` and `PluginDebugDrawStyle` are compiled into your plugin by value. They will never be reordered or extended -- any future additions arrive as new structs.

---

#### hooks->Network

`IPluginNetworkChannel` -- typed packet send/receive between client and server. Available on **both client and server builds**. Always `nullptr` on generic (non-client, non-server) builds.

Use the typed helpers from `plugin_network_helpers.h` rather than calling `IPluginNetworkChannel` directly.

**Define a packet:**

```cpp
#pragma pack(push, 1)
struct MyPacket {
    float x, y, z;
    int32_t flags;
};
#pragma pack(pop)
```

**Server -- send to clients:**

```cpp
#include "plugin_network_helpers.h"

// Send to all connected clients
MyPacket pkt = { 1.0f, 2.0f, 3.0f, 42 };
Network::SendPacketToAllClients(g_self->hooks, g_self, pkt);

// Send to a specific player controller
Network::SendPacketToPlayer(g_self->hooks, g_self, playerController, pkt);

// Receive on server (register in PluginInit)
Network::OnServerReceive<MyPacket>(g_self->hooks, g_self,
    [](void* playerController, const MyPacket& p) {
        // handle packet from a client
    });
```

**Client -- send to server:**

```cpp
// Send to server
Network::SendPacketToServer(g_self->hooks, g_self, pkt);

// Receive on client (register in PluginInit)
Network::OnReceive<MyPacket>(g_self->hooks, g_self,
    [](const MyPacket& p) {
        // handle packet from the server
    });
```

**Null-check on generic builds:**

```cpp
if (g_self->hooks->Network) {
    Network::SendPacketToAllClients(g_self->hooks, g_self, pkt);
}
```

Packets are routed by plugin name (from `self->name`) and type tag, so different plugins cannot accidentally receive each other's packets.

#### Sending to another plugin (interface 83)

The sends above reach your own plugin on the other side. Two more name the plugin the message is for, so a client-only plugin can talk to a server plugin with a different name.

| Accessor | Call it on | Reaches |
|---|---|---|
| `PluginOptSendToServerPlugin(network)` | the client | a plugin on the server |
| `PluginOptSendToClientPlugin(network)` | the server (or host) | a plugin on one player's client |

Each returns `nullptr` on an older ModLoader, so turn the feature off then. To use them and still load on older loaders, set `PLUGIN_OPTIONAL_INTERFACE=83` in your project, add `PLUGIN_EXPORT_HOST_INFO()` to one source file, and reach them only through the accessors.

```cpp
void AskOtherPlugin(const char* text)   // client, from your Tick
{
    auto send = PluginOptSendToServerPlugin(g_self->hooks->Network);
    if (!send) return;                  // this ModLoader is too old

    const int result = send(g_self, "OtherPlugin", "myplugin.ask",
                            reinterpret_cast<const uint8_t*>(text), strlen(text));
    if (result == -1)
        g_self->logger->Info(g_self, "The server does not have OtherPlugin.");
}
```

The receiver changes nothing: it registers a handler as usual, and the handler's plugin name is its own. The loader does not say which plugin sent the message, so put that in the data if the receiver needs it. Treat what arrives as untrusted. To reply, send to the first plugin by name with the other accessor.

| Result | Meaning |
|---|---|
| `1` | Queued. It does not say the other plugin handled it. |
| `0` | Not ready: no connection, the server or that player's client has not finished reporting, or the send failed. Try again later. |
| `-1` | The other side's plugin list does not have that plugin. |
| `-2` | Bad arguments (see below), including a null player controller. |
| `-3` | Called on the wrong side. |

The target name and the tag are 1 to 256 bytes with no control characters. A target name also cannot hold `:` or start with `$`. The data is at most 65536 bytes and may be empty (`data` can then be null; the handler gets size 0). Keep messages under about 1400 bytes where you can. Call these from the same place you call the other sends, such as your Tick.

The sender's version is not checked, so put your own protocol version in the data. One check can still drop a message after a `1`: if the client also has a plugin with the target's name, at a version the ModLoader does not pair with the server's copy, the server drops what that client sends it.

The lists behind `-1` can briefly be out of date. From v83 a server sends its list again about a second after its plugins change (a reload, a late load or an unload). An older server sends its list only when the client reports, so there a plugin it loaded later gives `-1` until then (a rejoin does that). A very long plugin list can be cut short, and a plugin left out of it gives `-1`. A server on an older ModLoader may send no list, and then the call returns `1`.


**Optional: `GetPluginWireInfo`.** Packets only flow between copies of a plugin that have the same version string. If you release a new version whose packet layout did not change, export `GetPluginWireInfo` so the older copy keeps receiving your data. Without it, versions must match exactly. Example: version 0.12.0 has the same layout as 0.11.0, so it lists 0.11.0:

```cpp
static const PluginWireInfo kWire = { kSchemaVersion, "0.11.0" };
extern "C" __declspec(dllexport) const PluginWireInfo* GetPluginWireInfo() { return &kWire; }
```

`wireId` is a number you raise whenever the layout changes. `acceptVersions` is a `;`-separated list of exact version strings with the same layout. The header comment above `PluginWireInfo` has the full rules.

---

#### hooks->NativePointers

`IPluginNativePointers` -- resolved addresses of every function the modloader hooks internally (v21). Useful for installing your own hook on top of the same site, or for verifying a pattern scan result against a known address.

All functions return `0` if the address was not resolved (pattern not found, or not applicable to the current build).

```cpp
auto* np = hooks->NativePointers;

uintptr_t tickAddr    = np->EngineTick();
uintptr_t wbpAddr     = np->WorldBeginPlay();
uintptr_t actorAddr   = np->ActorBeginPlay();
uintptr_t hudAddr     = np->HUDPostRender(); // 0 on server/generic
```

Full list of available accessors:

| Method | Description |
|--------|-------------|
| `EngineLoopInit()` | FEngineLoop::Init |
| `GameEngineInit()` | UGameEngine::Init |
| `EngineLoopExit()` | FEngineLoop::Exit |
| `EnginePreExit()` | EnginePreExit |
| `EngineTick()` | UGameEngine::Tick |
| `WorldBeginPlay()` | UWorld::BeginPlay |
| `WorldEndPlay()` | UWorld::EndPlay |
| `SaveLoaded()` | UCrMassSaveSubsystem::OnSaveLoaded |
| `ExperienceLoadComplete()` | UCrExperienceManagerComponent::OnExperienceLoadComplete |
| `ActorBeginPlay()` | AActor::BeginPlay |
| `PlayerJoined()` | ACrGameModeBase::PostLogin |
| `PlayerLeft()` | ACrGameModeBase::Logout |
| `SpawnerActivate()` | AAbstractMassEnemySpawner::ActivateSpawner |
| `SpawnerDeactivate()` | AAbstractMassEnemySpawner::DeactivateSpawner |
| `SpawnerDoSpawning()` | AMassSpawner::DoSpawning |
| `HUDPostRender()` | AHUD::PostRender -- client only, 0 on server/generic |
| `ClientMessageExec()` | Client message exec -- client only, 0 on server/generic |
| `CraftingFinished()` | ACrCrafter::NativeOnItemCraftingComplete (v44). Cast to: `void(__fastcall*)(void* thisPtr, uint64_t entityHandle, uint64_t signalName)` |

---

#### hooks->Text

`IPluginTextUtils` -- resolved native addresses for FText/FString conversion and localization key construction. Available on all builds.

```cpp
auto* text = hooks->Text;

// Trampoline address of FText::AsLocalizable_Advanced, or 0 if not hooked.
// Cast to: FText*(__fastcall*)(FText* result, const FTextKey* Namespace, const FTextKey* Key, const wchar_t* String)
uintptr_t asLocalizableAddr = text->AsLocalizable_Advanced();

// Resolved address of UKismetTextLibrary::Conv_TextToString, or 0 if not found.
// Cast to: FString*(__fastcall*)(FString* result, const FText* InText)
uintptr_t convToStringAddr = text->Conv_TextToString();

// Trampoline address of FTextKey::FTextKey(const wchar_t*), or 0 if not hooked.
// Use this to build the Namespace/Key arguments AsLocalizable_Advanced needs --
// FTextKey is an interned-string-table index and cannot be constructed any other way.
// Cast to: void(__fastcall*)(FTextKey* this, const wchar_t* InStr)
uintptr_t makeTextKeyAddr = text->MakeTextKey();
```

---

#### hooks->NetMode

`IPluginNetModeInfo` -- network mode queries (v36). Available on **server and client builds**; `nullptr` on generic.

```cpp
if (hooks->NetMode) {
    EPluginNetMode mode = hooks->NetMode->GetNetMode();
    // EPluginNetMode::Standalone, DedicatedServer, ListenServer, Client, or Unknown
    // (Unknown if not resolved yet, e.g. called before world begin play)

    bool isMultiplayer = hooks->NetMode->IsMultiplayer(); // ListenServer or Client
    bool isServer      = hooks->NetMode->IsServer();      // DedicatedServer or ListenServer
}
```

---

#### hooks->ImGuiTextures

`IPluginImGuiTextures` -- load and render images without direct D3D12 access (v37). **Client builds only. Always null-check.**

**Threading rule: `Load*` functions block on a GPU copy and must be called from a game-thread callback (`PluginInit`, `OnExperienceLoadComplete`, etc.) -- never from inside an ImGui render callback**, or the render thread stalls and can crash with DLSS/Streamline active.

```cpp
static PluginTextureHandle g_tex = nullptr;

// Load once, from a game-thread callback (not the render callback)
if (hooks->ImGuiTextures) {
    g_tex = hooks->ImGuiTextures->LoadFromFile("C:\\path\\to\\icon.png", "MyIcon");
    // Also available: LoadFromMemory(data, size, name), LoadFromRGBA(pixels, w, h, name),
    // LoadFromUTexture2D(sdkTexture, name) -- copies an in-engine UTexture2D.
    // All throw std::out_of_range if every slot is in use; check GetFreeSlotCount() first
    // if you want to avoid the exception. Return NULL (no throw) if D3D12 isn't ready yet.
}

// Render from inside a panel/widget render callback
void RenderMyPanel(IModLoaderImGui* imgui) {
    if (g_tex) {
        int w, h;
        hooks->ImGuiTextures->GetSize(g_tex, &w, &h);
        hooks->ImGuiTextures->Image(g_tex, 0, 0); // 0,0 = use natural size
        if (hooks->ImGuiTextures->ImageButton("icon_btn", g_tex, 32, 32)) { /* clicked */ }
    }
}

// Free in PluginShutdown (or whenever no longer needed; safe to call with NULL,
// and since v70 safe to call from any thread at any time)
if (hooks->ImGuiTextures && g_tex) {
    hooks->ImGuiTextures->FreeTexture(g_tex);
    g_tex = nullptr;
}
```

Textures loaded with the same `name` (case-insensitive) share one GPU resource and are refcounted -- every successful `Load*` call must be paired with exactly one `FreeTexture` call. Capacity is currently 4096 slots (v45); query with `GetFreeSlotCount()` / `GetCapacity()`.

**`FreeTexture` is safe at any time (v70).** It retires the texture rather than destroying it: the handle stops drawing immediately, and the GPU resource and its slot are released once every frame that could have used them has finished. You can free from the game thread, from a render callback, or during a world transition, with no frame-counting or delays. Before v70 a game-thread `FreeTexture` could release a resource the render thread's in-flight command list still used, and the GPU faulted. The slot becomes reusable a frame or two later, so `GetFreeSlotCount` does not count it until then. This is a loader-side change, so it applies to plugins built against older headers too.

##### Item icons (item_icons.h)

**Superseded by the image library.** New plugins should use [`plugin_images.h`](#drawing-library-images-plugin_imagesh). This helper stays for plugins that must run on loaders without the image library.

`include/item_icons.h` loads the game's item icons for you. An icon is copied into the loader the first time a window draws it, a few per tick, so nothing waits for all of them at start-up. Include it after `plugin_interface.h` and the Game-SDK headers. It is for client builds: on a server or generic build `Init` returns `false` and the rest does nothing.

The plugin tells it how to read an item, through its own fields:

```cpp
#include "item_icons.h"

static ItemIcons::Loader g_icons;

static std::string UniqueNameOf(SDK::UAuItemDataBase* item) { /* the item's UniqueItemName, or "" */ }
static const SDK::FSlateBrush* IconOf(SDK::UAuItemDataBase* item) { /* the item's ItemIcon, or nullptr */ }

// PluginInit
g_icons.Init(self, "MyPlugin", { &UniqueNameOf, &IconOf });

// Engine tick (game thread): loads the icons asked for since the last tick
g_icons.Tick();

// Render callback: icon, then a 6 px gap
g_icons.Draw(imgui, hooks->ImGuiTextures, uniqueItemName, 20.0f);

// PluginShutdown
g_icons.Shutdown();
```

- `Init(self, tag, accessors, budgetMs)` -- `tag` starts the log lines. `budgetMs` is how long one `Tick` may spend loading icons (default `IconRequests::kDefaultBudgetMs`, 8 ms). A tick always loads at least one. Init holds the splash screen until the item scan is done.
- `Draw(imgui, textures, name, size, gap)` -- draws the icon at the cursor and moves on by `gap` (default 6). While the icon loads it leaves an empty square of the same size, so text after it does not move. An item with no icon takes no room.
- `Get(name)` -- the `PluginTextureHandle`, or `nullptr` if the item has no icon or it has not loaded yet. Asking for an item that has an icon queues it.
- `Has(name)` -- `true` if the item has an icon, loaded or not.
- `IconIs(name, textureId)` -- `true` if the item's icon is the texture whose `GetFullName()` is `textureId`. Game thread.

`Tick` and `IconIs` run on the game thread. `Init` can run in `PluginInit`: it only posts the scan to the game thread. `Get`, `Has` and `Draw` can run on any thread, so call them from the render callback. `Shutdown` frees the handles and touches no game object. Nothing keeps a game object between ticks.

##### Drawing library images (plugin_images.h)

The image library is the loader's one place for game images. It reads an image the first time it is drawn, keeps a small copy for the session and gives copies up only when its memory cap is reached. It replaces the item icon helper above for new plugins: use `include/plugin_images.h` and `hooks->Images` instead of `item_icons.h`. The library is client only. Include `plugin_images.h` after `plugin_interface.h`.

**Loader requirement.** `hooks->Images` exists only in a loader release that has the image library (interface v77, loader 1.24.0 or newer); it is null on a server or generic build. A plugin built against a header that has the table needs such a loader, and an older loader refuses it. A plugin built against a header without the table still compiles the same `PluginImages::Image` call: it reserves the space and draws nothing. `PluginImages::Image` calls `GetSized`, the last entry of the table. Declare 77 when using the image library: set `PLUGIN_NEEDS_INTERFACE=77` in the project (the default is 75, which hides `hooks->Images`). A plugin may deliberately declare 75 only when it uses neither v77 image-library nor v78 triangle functionality and needs compatibility with loaders that support at most v75, or when it asks for 77 as an optional level (`PLUGIN_OPTIONAL_INTERFACE=77` with `PLUGIN_EXPORT_HOST_INFO()`, see the README): `PluginImages::Image` then takes the table from `PluginOptImages`, which is non-null only on a loader that reported level 77 (ModLoader 1.28.0 and later), and reserves the space on any other. Older loaders reject plugins declaring a version above their maximum. Check `hooks->Images` before you call the table yourself.

1. Get an id once and keep it. The same name or path always gives the same id.
2. In the render callback, call `PluginImages::Image` with that id and a size.

```cpp
#include "plugin_images.h"

static PluginImageId g_ironId = 0;

// PluginInit (any thread)
if (hooks->Images)
    g_ironId = hooks->Images->Item(self, "Iron_Plate");

// Render callback: a 32 x 32 image, then the label on the same line
PluginImages::Image(imgui, hooks, g_ironId, 32.0f, 32.0f);
imgui->SameLine(0, -1);
imgui->Text("Iron plate");
```

**Getting an id.**

| Call | Gives the id of | Thread |
|---|---|---|
| `Item(self, uniqueItemName)` | an item's image | any |
| `Path(self, textureObjectPath)` | a texture by object path, `"/Game/.../T_X.T_X"` | any |
| `FromTexture(self, texture)` | a live `SDK::UTexture2D*`; the same id `Path` gives for its object path | game thread only |

`FromTexture` keeps no pointer. Called off the game thread it returns 0.

**Items with no unique name.** Some items have none, the Ammo item and the building blueprints for example. Ask for those by the name of the item's data asset: `hooks->Images->Item(self, "I_AmmoItem")`. The class name (`"I_AmmoItem_C"`) and the default object's name (`"Default__I_AmmoItem_C"`) work too, in any case, and a unique name wins over an asset name. Never pass `"None"`: it names no item and ends as `PLUGIN_IMAGE_NO_IMAGE`.

**An id loads nothing.** `Item`, `Path` and `FromTexture` only hand out the id. The image is read once it is drawn through `PluginImages::Image`, or once you call `Get(id)`. Rows that are scrolled out of view are never read.

**Drawing.** One call does this:

- If the rectangle is scrolled out of view, it reserves the space and does not ask the library.
- If the image is ready, it draws it.
- If not, it reserves the same space, so the row keeps its height and the text after it does not move when the image arrives.
- With the `CollapseNoImage` flag, an item that has no image takes no space: `PluginImages::Image(imgui, hooks, id, 32.0f, 32.0f, PluginImages::CollapseNoImage)`.

The helper keeps nothing, so call it again on the next frame. Call it from a render callback.

**Size.** `w` and `h` are screen pixels. The helper asks the loader for a copy of the image made for the longer side of the box, so draw at the size you want and do not scale the result yourself. The smallest size is 28 pixels (`PluginImages::kMinSize`): a smaller size is raised to it, and the item takes the raised size, so use `kMinSize` when you lay out a row. The item is always the `w` by `h` box you asked for (after the minimum), on every path: before the copy is ready the helper draws the stored image scaled into the box, and when the copy is ready it draws the copy into the same box. A square box gets the copy 1:1; a copy of any other size, or a box that is not square, is scaled into the box, so the row never changes size when the copy arrives.

**Size from the font.** `PluginImages::SizeForFont(imgui, sizeAtDefault)` gives the size for the loader's current font, so icons grow with it. Pass the size you want at the default 15 px font (`PluginImages::kDefaultFontSize`): `SizeForFont(imgui, 28.0f)` for one-line rows and `SizeForFont(imgui, 40.0f)` for two-line rows. At an 18 px font those are 34 and 48. The result is whole pixels, at least `kMinSize` and at most `kMaxSize` (256). Work it out once per frame and use as few distinct sizes per picture as you can: the loader keeps 3 sharp copies of each picture and 256 in all. `SizeForFont(sizeAtDefault, fontSize, defaultFontSize)` is the same sum for any font size.

**Icon beside text.** `PluginImages::IconRow(imgui, hooks, id, image, lines, drawText)` draws the picture beside `lines` lines of text. The picture is as tall as those lines (line heights plus the spacing between them) in the current font, in whole pixels from `kMinSize` to `kMaxSize`. At the default theme one line gives 28 (the floor) and two lines give 36. The text goes in a group, and whichever side is shorter is centred on the other. `id` goes on the ID stack, so give each row its own. The size comes from `lines` and the font only, so a line that wraps does not change it. `PluginImages::SizeForLines(imgui, lines)` gives the same size on its own.

```cpp
for (const auto& recipe : recipes)
{
    PluginImages::IconRow(imgui, hooks, recipe.name.c_str(), recipe.imageId, 2, [&]
    {
        imgui->Text(recipe.name.c_str());
        imgui->Text(recipe.detail.c_str());
    });
}
```

If you draw without the helper, call `hooks->Images->GetSized(id, size, &w, &h)` with `size` the longer side in whole pixels. It is `Get` for a known size. When it fills in `w` and `h`, the texture is a copy of exactly that size: draw it at `w` by `h`, with no scaling. When `w` and `h` come back 0, it is the stored image: draw it scaled into your box. Like `Get`, the texture is valid for this frame only.

**The four states.** `State(id)` returns one of these. `Get(id)` returns the texture only when the state is `PLUGIN_IMAGE_READY`, and it is valid for this frame only.

| State | Meaning | What a plugin shows |
|---|---|---|
| `PLUGIN_IMAGE_NONE` | id 0, unknown, not asked for yet, failed, over the cap, no version map rows on this build, or the library is off | an empty square of the same size |
| `PLUGIN_IMAGE_WAITING` | asked for, being read | an empty square of the same size |
| `PLUGIN_IMAGE_READY` | `Get` returns a texture | the image |
| `PLUGIN_IMAGE_NO_IMAGE` | the item or building resolved and has no image | nothing, or an empty square (see `CollapseNoImage`) |

`PluginImages::Image` already does the right thing for each row, so you only read `State` if you draw by hand.

**Comparing images.** An item id and a texture id can name the same image. `Canonical(id)` maps an id to the one id of its image, so two ids are the same image when their `Canonical` values are equal. You need it only to compare an item id with a texture id. Before an item is resolved it returns the id unchanged. It can be called from any thread.

**Sets.** `UseSets(self, sets)` tells the loader which kinds of images your plugin draws, so it can load them in the background: `PLUGIN_IMAGE_SET_ITEMS`, `PLUGIN_IMAGE_SET_BUILDINGS`, or both ORed together. Pass 0 to clear. The sets are dropped when your plugin unloads. Preloading is a player setting in the loader and is off by default, so never depend on it: draw through `PluginImages::Image` as above and treat preload as a speed-up that may not happen.

```cpp
// PluginInit
if (hooks->Images)
    hooks->Images->UseSets(self, PLUGIN_IMAGE_SET_ITEMS | PLUGIN_IMAGE_SET_BUILDINGS);
```

---

#### hooks->Splash

`IPluginSplash` -- push status/progress feedback to the startup splash window during `PluginInit` (v40). **Client builds only. Always null-check.** All text is UTF-8; safe to call from any thread.

```cpp
if (hooks->Splash && hooks->Splash->IsVisible()) {
    hooks->Splash->SetSubStatus("Loading MyPlugin assets...");
    hooks->Splash->SetSubProgress(0.5f);
}
// Hide the secondary bar when done
if (hooks->Splash) {
    hooks->Splash->ClearSubBar();
}
```

**Holding the splash open past normal startup (v41)** -- needed if you `PostToGameThread` async work during `PluginInit` that needs to keep updating the splash:

```cpp
bool PluginInit(IPluginSelf* self) {
    if (self->hooks->Splash) {
        self->hooks->Splash->AcquireSplashHold();
    }
    self->hooks->Engine->PostToGameThread([](void*) {
        // ... async work, can call SetSubStatus/SetSubProgress here ...
        GetHooks()->Splash->ReleaseSplashHold(); // exactly once, when done or on failure
    }, nullptr);
    return true;
}
```

The init thread waits up to 30s for all holds to drain before closing the splash.

---

#### hooks->HttpServer

`IPluginHttpServer` -- HTTP intercept interface (v22). **Server builds only. Always `nullptr` on client and generic builds.** Always null-check before use.

The modloader hooks into Unreal Engines existing lightweight HTTP server. `hooks->HttpServer` lets your plugin mount routes under `/<pluginName>/...` (case-insensitive).
Because we hook into the existing HTTP server, we are able to host HTTP static pages and raw response routes (such as game states) directly on the same port the server uses already for its Server Manager.

Three route types are available:

**Static file routes** serve files from disk:

```cpp
// URL: /<self->name>/ui/...
// Files served from: <exe_dir>\Plugins\<self->name>\ui\
if (hooks->HttpServer) {
    hooks->HttpServer->AddRoute(self, "ui");
}
// In PluginShutdown:
if (hooks->HttpServer) {
    hooks->HttpServer->RemoveRoute(self, "ui");
}
```

**Raw-response routes** let your plugin handle any URL prefix and write any response body:

```cpp
void MyApiHandler(const PluginHttpRequest* req, PluginHttpResponse* resp)
{
    // req->url, req->method, req->body, req->bodyLen are available
    static const char* body = "{\"status\":\"ok\"}";
    resp->statusCode   = 200;
    resp->contentType  = "application/json";
    resp->body         = body;
    resp->bodyLen      = strlen(body);
}

// URL matched: /<self->name>/api/...
if (hooks->HttpServer) {
    hooks->HttpServer->AddRawRoute(self, "api", &MyApiHandler);
}
// In PluginShutdown:
if (hooks->HttpServer) {
    hooks->HttpServer->RemoveRawRoute(self, "api");
}
```

**Raw-request filters** inspect every incoming request before any route fires. Return `HttpRequestAction::Deny` to send a `403 Forbidden` and stop all further processing; return `HttpRequestAction::Approve` to continue:

```cpp
HttpRequestAction MyFilter(const PluginHttpRequest* req)
{
    if (strstr(req->url, "/admin") && !IsAuthorized(req))
        return HttpRequestAction::Deny;
    return HttpRequestAction::Approve;
}

if (hooks->HttpServer) {
    hooks->HttpServer->RegisterOnRawRequest(&MyFilter);
}
// In PluginShutdown:
if (hooks->HttpServer) {
    hooks->HttpServer->UnregisterOnRawRequest(&MyFilter);
}
```

Processing order for every incoming request:
1. Raw-request filters — first `Deny` sends 403 and stops everything.
2. Raw-response routes — plugin-owned handler.
3. Static-file routes — served from disk.
4. Pass-through — engine's built-in handler (404 for unknown paths).

---

#### hooks->Crafting

`IPluginCraftingEvents` -- fired whenever any crafting building finishes crafting an item (v44). Available on all builds.

```cpp
// crafter           : the ACrCrafter* (or subclass) that finished crafting, as void*
// craftingComponent : the building's UCrCraftingComponent*, as void* (may be null)
// entityIndex       : FMassEntityHandle::Index for the crafter's Mass entity
// entitySerial      : FMassEntityHandle::SerialNumber for the crafter's Mass entity
void OnCraftingFinished(void* crafter, void* craftingComponent, int32_t entityIndex, int32_t entitySerial) {
    LOG_INFO("Crafting finished: crafter=%p entity=(%d,%d)", crafter, entityIndex, entitySerial);
}
hooks->Crafting->RegisterOnCraftingFinished(&OnCraftingFinished);
hooks->Crafting->UnregisterOnCraftingFinished(&OnCraftingFinished); // call in PluginShutdown
```

Fires for any crafting building type -- Crafter, Forge, Refinery, Factory, Assembler, Exporter, FoodProcessor, ItemPrinter, etc.

---

#### hooks->ObjectWalker

`IPluginObjectWalker` -- walks `SDK::UObject::GObjects` on demand and lets you find objects by class/object name and invoke a `UFunction` on one by name via `ProcessEvent` (v47). Available on all builds.

**On-demand only:** there is no hook into UObject construction, so nothing fires live as objects spawn -- every call walks GObjects synchronously (tens of thousands of entries) and you are responsible for caching results, not calling these every tick.

**Caller-buffer API:** `WalkAllObjectsInto`, `FindObjectsByClassNameInto`, and `FindObjectsByNameInto` fill a plugin-owned `PluginObjectInfo` array you pass in -- nothing is allocated by the modloader, so no memory crosses the DLL boundary in either direction (same pattern as `IPluginHookScanner`'s `FindAllPatternsInMainModule`). Each returns the **total** match count, which may exceed the buffer's `capacity` if there were more matches than you had room for; compare the return value against `capacity` to detect truncation and re-call with a bigger buffer if you need every match.

**Lookup mode:** every find/walk function takes a `PluginObjectLookupMode` so you don't need to know raw `EObjectFlags` bit values to skip template objects:

```cpp
enum PluginObjectLookupMode : int32_t {
    PluginObjectLookup_Both         = 0, // CDOs, archetypes, and live instances
    PluginObjectLookup_InstanceOnly = 1, // skips ClassDefaultObject + ArchetypeObject -- use this to find a real spawned instance
    PluginObjectLookup_CDOOnly      = 2, // only the ClassDefaultObject
};
```

```cpp
if (!hooks->ObjectWalker->IsReady()) return; // gate everything on this (true after EngineInit)

// Find the first live instance of a class by its short name. FindFirstObjectByName
// matches by FName, not class -- for class-based lookup use FindObjectsByClassNameInto
// with capacity 1 if you only need the first hit.
void* obj = hooks->ObjectWalker->FindFirstObjectByName("CrSaveSubsystem");

// Find up to 16 live (non-CDO, non-archetype) instances of a class by short name.
PluginObjectInfo results[16];
int total = hooks->ObjectWalker->FindObjectsByClassNameInto(
    "PlayerState", PluginObjectLookup_InstanceOnly, results, 16);

for (int i = 0; i < total && i < 16; ++i) {
    LOG_INFO("Found %s (object=%p, flags=0x%08X)",
        results[i].className, results[i].object, results[i].objectFlags);
}
if (total > 16) {
    LOG_WARN("FindObjectsByClassNameInto truncated: %d matches, only room for 16", total);
}

// Walk literally everything (expensive -- cache results, don't call per-tick).
// Pass nullptr/0 to just get a count first, then size your buffer.
int count = hooks->ObjectWalker->WalkAllObjectsInto(PluginObjectLookup_Both, nullptr, 0);

// Invoke a UFunction by name via ProcessEvent. paramsBuffer must already match
// the target UFunction's native Params struct layout exactly -- no marshaling
// is performed (pass nullptr for a void(), no-param UFunction).
bool ok = hooks->ObjectWalker->InvokeUFunctionByName(obj, "CrSaveSubsystem", "SomeFunction", nullptr);

// Resolve once, call many times -- avoids repeated by-name lookups in a loop
void* fn = hooks->ObjectWalker->ResolveUFunction("CrSaveSubsystem", "SomeFunction");
if (fn) {
    hooks->ObjectWalker->InvokeResolvedUFunction(obj, fn, nullptr);
}
```

`PluginObjectInfo` fields: `object` (`void*`), `className` (`char[128]`, truncated if longer), `objectName` (`char[256]`, truncated if longer), `nameNumber`, `objectFlags`, `objectIndex`. `className`/`objectName` are fixed buffers, not pointers -- safe to read any time after the call returns, unlike a pointer into a temporary.

---

#### hooks->Delegate

`IPluginDelegateHook` -- splices a synthetic UFunction into an existing UE5 multicast delegate (e.g. `SDK::UCrSaveSubsystem::OnAfterSave`) so your plugin gets a callback when it broadcasts, without the modloader needing a dedicated hand-written hook for every delegate someone might want. Available on all builds.

It works by cloning an existing native `UFunction` (used purely as a safe field-layout template -- its actual behavior is irrelevant and never invoked), giving the clone a private synthetic name, and resolving that name through a hook on `UClass::FindFunctionByName`. No real `UClass`'s function table is ever modified, so nothing else that resolves the same real function name is affected. Multiple hooks -- even several on the exact same delegate -- can be active at once, each with its own handle.

Callbacks are deliberately parameterless: `PluginDelegateCallback` only receives `userContext`, not the delegate's broadcast arguments.

```cpp
static IPluginSelf* g_self = nullptr;
static DelegateHookHandle g_saveHookHandle = 0;

// Fires every time the host object's delegate broadcasts. userContext is
// whatever you passed to Hook() -- handed back unchanged, useful for
// telling apart multiple registrations that share one callback.
void OnAfterSaveFired(void* userContext)
{
    LOG_INFO("Save completed!");
}

bool PluginInit(IPluginSelf* self)
{
    g_self = self;

    // Find the live CrSaveSubsystem instance (a GameInstanceSubsystem --
    // always exists once the game world is up).
    void* saveSubsystem = self->hooks->ObjectWalker->FindFirstObjectByName("CrSaveSubsystem");
    if (!saveSubsystem) {
        LOG_WARN("CrSaveSubsystem not found yet");
        return true; // not fatal -- just couldn't hook this time
    }

    // delegatePtr must point directly at the TMulticastInlineDelegate<...>
    // member itself (compute its address from the class's known field offset).
    void* delegatePtr = static_cast<uint8_t*>(saveSubsystem) + 0x188; // OnAfterSave offset

    // hostClassName/hostFuncName are optional -- pass nullptr for both (as
    // here) to use the modloader's built-in template UFunction. You only
    // need to supply your own if you have a specific reason not to depend
    // on the built-in default.
    g_saveHookHandle = self->hooks->Delegate->Hook(
        delegatePtr,
        saveSubsystem,
        nullptr,    // hostClassName -- use modloader's built-in template
        nullptr,    // hostFuncName
        &OnAfterSaveFired,
        nullptr);   // userContext

    if (g_saveHookHandle)
        LOG_INFO("Hooked OnAfterSave");
    else
        LOG_ERROR("Failed to hook OnAfterSave");

    return true;
}

void PluginShutdown()
{
    if (g_saveHookHandle) {
        g_self->hooks->Delegate->Unhook(g_saveHookHandle);
        g_saveHookHandle = 0;
    }
}
```

Key points:
- `Hook()` returns `0` on failure, a non-zero `DelegateHookHandle` on success -- always check it.
- `delegatePtr` must point at the live `TMulticastInlineDelegate<...>` member itself, not the owning object.
- `hostObject` is whatever object the delegate will report as broadcasting on -- typically the same object `delegatePtr` lives inside.
- `hostClassName`/`hostFuncName` are optional -- pass `nullptr` for both to use the modloader's built-in template `UFunction`. Only supply your own if you have a specific reason not to depend on the built-in default.
- Always `Unhook()` in `PluginShutdown` -- the splice lives in the engine's live `InvocationList`, so a leaked hook keeps firing into freed plugin memory after unload.
- `IsHooked(handle)` returns whether a handle is still active.

---

#### hooks->ObjectProperties

`IPluginObjectProperties` -- resolves a `UPROPERTY`/`FProperty` by class name + property name, then reads/writes it through typed accessors (v47). Available on all builds.

**Why this exists:** every time the game updates and the SDK is re-dumped with Dumper-7, struct field offsets can shift. Code that does `reinterpret_cast<SDK::SomeClass*>(ptr)->SomeField` bakes that offset in at compile time -- a shifted offset means a recompile. `hooks->ObjectProperties` instead looks up the property by **name** against the live `UClass`'s reflection metadata every call, so the offset is always read fresh from the running build. As long as the property's name doesn't change, your plugin does not need to be recompiled after a game update.

This only covers properties with a `UPROPERTY`/`FProperty` entry in the engine's reflection system. Plain native C++ members with no reflection metadata (no `UPROPERTY`) cannot be looked up by name here and still need a hand-derived raw offset.

**Resolve once, use many times:**

```cpp
// By class name + property name (walks the class's property list + SuperStruct chain)
PluginPropertyHandle pingProp = hooks->ObjectProperties->FindPropertyByName("PlayerState", "CompressedPing");

// Or directly from a live object (skips the by-name class lookup)
PluginPropertyHandle pingProp2 = hooks->ObjectProperties->FindPropertyOnObject(playerStateObj, "CompressedPing");

if (!pingProp) { LOG_WARN("CompressedPing property not found"); return; }
```

**Typed getters/setters** validate the property's reflection type before touching memory and return `false` on a mismatch:

```cpp
bool ok;
int64_t pingValue = 0;
ok = hooks->ObjectProperties->GetIntProperty(playerStateObj, pingProp, &pingValue);

double health = 0.0;
hooks->ObjectProperties->GetFloatProperty(actorObj, healthProp, &health);   // FloatProperty or DoubleProperty
hooks->ObjectProperties->SetFloatProperty(actorObj, healthProp, 100.0);

bool isDead = false;
hooks->ObjectProperties->GetBoolProperty(actorObj, isDeadProp, &isDead);    // handles packed bitfield bools correctly

void* owner = nullptr;
hooks->ObjectProperties->GetObjectProperty(actorObj, ownerProp, &owner);    // raw-pointer UObject* properties only

char name[256];
hooks->ObjectProperties->GetStringProperty(playerStateObj, nameProp, name, sizeof(name)); // FString -- read-only
hooks->ObjectProperties->GetNameProperty(objectObj, fnameProp, name, sizeof(name));        // FName -- read-only
```

`GetIntProperty`/`SetIntProperty` handle any signed/unsigned integer width (Byte/Int8/Int16/UInt16/Int32/UInt32/Int64/UInt64) and widen/narrow through `int64_t`. String and Name properties are **read-only**: `FString`/`FName` own their own backing storage, and writing one in place safely needs the engine's own string allocator, which is out of scope here.

**Querying a property's type and size** -- useful when you don't know ahead of time what kind of property you resolved:

```cpp
PluginPropertyKind kind = hooks->ObjectProperties->GetPropertyKind(pingProp);
// PluginPropertyKind::Bool, Int, Float, Name, Str, Object, Struct, Array, Enum, Unsupported, Unknown

size_t size = hooks->ObjectProperties->GetPropertySize(pingProp);       // ElementSize * ArrayDim
int32_t arrayDim = hooks->ObjectProperties->GetPropertyArrayDim(pingProp);

// Struct-typed properties: get the nested type's class name to recurse FindPropertyByName on it
char structTypeName[128];
if (hooks->ObjectProperties->GetPropertyStructTypeName(someStructProp, structTypeName, sizeof(structTypeName))) {
    PluginPropertyHandle innerProp = hooks->ObjectProperties->FindPropertyByName(structTypeName, "InnerField");
}
```

**Raw escape hatch** for property kinds with no typed accessor above (Array/Map/Set/Delegate/Enum/...) -- you do your own typed read at the returned pointer:

```cpp
void* raw = hooks->ObjectProperties->GetPropertyRawPtr(containerObj, someProp);
if (raw) {
    // e.g. for an ArrayProperty, raw points at the TArray<T> itself
}
```

`hooks->ObjectProperties->IsReady()` mirrors `hooks->ObjectWalker->IsReady()` -- gate all calls on it returning `true` (becomes true after `EngineInit`).

---

#### hooks->Console

`IPluginConsole` (v63, **all builds** -- never null on a v63 loader) registers commands into the
mod loader's own console registry and runs command lines from code with the output captured.

One registry, two front-ends: the ImGui developer console on client builds and the Win32 console
window on any build launched with `-console` (the only console a dedicated server has). A command
registered once works in whichever the user has, is listed by `help` under your plugin's name, and
completes with Tab. These are mod loader commands, not engine commands -- both consoles try this
registry first and fall through to the engine for anything it does not recognise. A leading `!`
skips the registry, for the few names (`help`, `version`) both sides answer to.

```cpp
static void Cmd_Balance(const char* const* argv, int argc,
                        PluginConsoleSink sink, void* userData)
{
    IPluginConsole* console = GetHooks()->Console;

    if (argc < 2) {
        console->Write(sink, PluginConsoleLineKind::Error, "usage: balance <player>");
        return;
    }
    console->Printf(sink, PluginConsoleLineKind::Output, "%s has %d credits",
                    argv[1], LookupBalance(argv[1]));
}

bool PluginInit(IPluginSelf* self)
{
    if (!self->hooks->Console) return true;          // loader older than v63

    PluginConsoleCommandDesc desc = {};
    desc.name       = "balance";
    desc.aliases    = "bal money";                   // space-separated, may be null
    desc.usage      = "balance <player>";
    desc.help       = "Show a player's credit balance";
    desc.handler    = Cmd_Balance;
    desc.userData   = &g_state;
    desc.gameThread = true;                          // reads engine state

    if (!self->hooks->Console->RegisterCommand(self, &desc))
        LOG_WARN("could not register 'balance' -- name already taken");
    return true;
}

void PluginShutdown()
{
    if (auto* s = GetSelf(); s && s->hooks && s->hooks->Console)
        s->hooks->Console->UnregisterAllCommands(s);
}
```

`argv[0]` is the command name **exactly as typed** (which may be one of your aliases);
`argv[1..argc-1]` are the arguments, split on whitespace with `"quoted runs"` collapsed into a
single entry. `argv` and its strings are valid for the call only. The loader copies every string
in `desc`, so they need not outlive the call.

**Output** is line-oriented and typed so the front-end can colour it:
`PluginConsoleLineKind::Output` (normal), `Notice` (dimmed headers and hints), `Error` (red).
`Printf` formats into a 1024-byte buffer. `Clear(sink)` wipes the scrollback where the front-end
has one.

**`gameThread`** makes the loader run your handler on the next engine tick instead of on the
console thread that typed the command. Set it for anything touching engine state -- the console
threads are a raw input reader and the render thread, and neither is safe for that. The cost is
that the command is queued: whatever typed it has already returned by the time you run.

**Capturing output from code** -- how you get a textual result out of a command for an RCON
bridge, an HTTP route, or a chat command:

```cpp
static void OnLine(PluginConsoleLineKind, const char* text, void* user)
{ static_cast<Capture*>(user)->text += text; static_cast<Capture*>(user)->text += "\n"; }

static void OnDone(void* user)
{ Capture* c = static_cast<Capture*>(user); Reply(c->text.c_str()); delete c; }

Capture* cap = new Capture();
if (!hooks->Console->Execute(self, "plugins", OnLine, OnDone, cap))
    delete cap;      // first token is not a registered command; nothing ran
```

**Engine commands too: `ExecuteWithEngine` (v69).** `Execute` only runs registered commands.
`ExecuteWithEngine` takes a line exactly as a person would type it into the `-console` window --
registered commands first, the engine for anything else, `!` to go straight to the engine -- so a
remote console can offer the lot through one call:

```cpp
Capture* cap = new Capture();
if (!hooks->Console->ExecuteWithEngine(self, line, OnLine, OnDone, cap))
    delete cap;      // only for a null/empty argument
```

That reaches `help`, `plugins`, every plugin's commands, cvars (`CrRepGraph.Foo 1`), and engine
exec commands (`log LogTemp Verbose`). Three differences from `Execute`:

- **Everything runs on the game thread**, including registered commands with `gameThread = false`.
  Neither callback ever fires on the calling thread, and both fire only once the engine ticks --
  never block the game thread waiting for `onComplete`.
- **An unknown command is an `Error` line, not a `false` return.** `false` means only a null or
  empty argument. On `true`, `onComplete` fires exactly once.
- **Engine output is whatever the command wrote to its `FOutputDevice`.** A command that only logs
  through `GLog` produces no lines here, the same as in the `-console` window without `-log`.

On a client, the engine route is `APlayerController::ConsoleCommand` when there is a local player
controller, and `UGameEngine::Exec` otherwise; a dedicated server always uses the latter. Note that
`exit` and `quit` are engine commands: sent through `ExecuteWithEngine` they shut the process down.
The `-console` window intercepts those two words; this does not.

| Function | Returns |
|----------|---------|
| `RegisterCommand(self, desc)` | `false` if a field is missing, or the name or an alias is taken |
| `UnregisterCommand(self, name)` | `false` if you do not own a command by that primary name |
| `UnregisterAllCommands(self)` | how many commands were removed |
| `HasCommand(name)` | `true` if any command, built-in or plugin, answers to that name or alias |
| `Write(sink, kind, text)` / `Printf(sink, kind, fmt, ...)` / `Clear(sink)` | -- |
| `Execute(self, line, onLine, onComplete, userData)` | `false` if the first token is not a command |
| `ExecuteWithEngine(self, line, onLine, onComplete, userData)` (v69) | `false` only for a null/empty argument |

**Three rules**, each of which is a crash the loader had to make impossible:

- **A sink is valid only inside the call it was handed to.** The front-end owns it. Stashing the
  handle and writing from a worker thread later is a use-after-free; the loader drops the write
  and logs, but the output is gone. Print everything before returning.
- **Unregister in `PluginShutdown`.** Handler addresses point into your module. The loader drops
  every command a plugin owns before freeing its DLL and re-validates a queued `gameThread`
  handler before calling it -- that is a safety net, not a design.
- **Output can arrive on the game thread.** A `gameThread` command's handler, and the `Execute`
  callbacks for one, run on a later tick from a different thread than the caller. Both must be
  thread-safe, and `userData` must outlive the call.

Command names are **case-insensitive and global** -- one namespace shared with the built-ins
(`help`, `plugins`, `reload`, `version`, ...) and every other plugin. `RegisterCommand` returns
`false` rather than shadowing an existing name, so check it and prefix anything generic with your
plugin's name.

#### hooks->GameMenu

`IPluginGameMenu` (v64, **client only** -- `nullptr` on server/generic builds) adds a row to the
game's own main menu and pause menu, next to OPTIONS and CREDITS, built out of the menu's own
button class so it looks, sounds and navigates like a stock row. The loader registers its own
MOD LOADER row the same way.

```cpp
static void OnMenuRow(void* userData) { OpenMyWindow(); }   // game thread; keep it short

bool PluginInit(IPluginSelf* self)
{
    if (self->hooks->GameMenu)                                 // null on server builds
    {
        PluginGameMenuEntryDesc desc = {};
        desc.id      = "mymod-settings";                       // stable across reloads
        desc.label   = "MY MOD";                               // the game upper-cases it anyway
        desc.targets = PLUGIN_GAME_MENU_MAIN | PLUGIN_GAME_MENU_PAUSE;
        desc.anchor  = PLUGIN_GAME_MENU_ANCHOR_AFTER_OPTIONS;
        desc.onClick = OnMenuRow;
        g_menuRow = self->hooks->GameMenu->AddEntry(self, &desc);
    }
    return true;
}

void PluginShutdown()
{
    if (auto* s = GetSelf(); s && s->hooks && s->hooks->GameMenu)
        s->hooks->GameMenu->RemoveAllEntries(s);
}
```

`IsAvailable()` can be `false`: the injection rests on two AOB patterns a game update can move,
and losing them costs the rows and nothing else. A plugin whose only UI entry point is a menu row
should check it and offer a keybind as well. A row added while a menu is on screen appears the
next time that menu is built.

#### hooks->Pak

`IPluginPak` (v67, **all builds** -- never null on a v67 loader) mounts pak files, and the IoStore
containers that go with them, into the running engine; keeps a registry of what is mounted so
nothing is mounted twice; and loads or spawns what is inside. `IsAvailable()` reports whether the
three engine entry points resolved on the binary you are running in -- a miss makes every
`Mount*` call return `PLUGIN_PAK_UNAVAILABLE` and nothing else.

**Read this first: what a mod pak has to be.** StarRupture ships its content as **IoStore
containers** (`pakchunk0-Windows.utoc` / `.ucas`); the `.pak` next to them is a thin index. In UE5
the package loader finds packages only through the package store, and the package store only
knows IoStore containers. So:

- A **`.pak` + `.utoc` + `.ucas` triplet** (same base name, same folder) is a full mod. The loader
  mounts the pak and the engine opens the container beside it in the same call. Assets load by
  path.
- A **bare `.pak`** with `.uasset` files inside mounts without complaint and loads nothing.
  `LoadObject` returns null for everything in it. The pak's own index still serves loose files
  (`.ini`, `.json`, `.txt`), which is a legitimate use.

Cook with IoStore enabled (the UE5 project default), or convert a legacy pak with
`retoc to-zen --version UE5_6`. Package paths must be under `/Game/...`, which is
`../../../StarRupture/Content/...` inside the pak; `/Game/Mods/<YourMod>/...` is a good convention.
The `pak load` console command tells you in one line whether a container is being served.

##### Mounting from a file

```cpp
static PluginPakHandle g_pak = nullptr;

bool PluginInit(IPluginSelf* self)
{
    IPluginPak* pak = self->hooks->Pak;
    if (!pak || !pak->IsAvailable())
    {
        LOG_WARN("pak mounting unavailable on this loader/build");
        return true;
    }

    PluginPakMountOptions opts = {};
    opts.order = PLUGIN_PAK_ORDER_DEFAULT;                     // 100: above every stock pak

    // Relative paths resolve against Plugins\<YourPlugin>\ -- ship the
    // triplet in a folder named after your plugin, next to the DLL.
    PluginPakResult r = pak->MountFile(self, "MyMod.pak", &opts, &g_pak);
    if (r < 0)
    {
        LOG_ERROR("MountFile failed: %s", pak->ResultToString(r));
        return false;
    }
    // PLUGIN_PAK_OK or PLUGIN_PAK_ALREADY_MOUNTED -- both leave g_pak valid.

    void* cls = pak->LoadClass("/Game/Mods/MyMod/BP_Turret.BP_Turret_C");   // UClass*
    if (!cls)
        LOG_WARN("BP_Turret did not load -- is the pak an IoStore container?");
    return true;
}
```

`PLUGIN_PAK_ALREADY_MOUNTED` is a **success**: the engine already had that file, mounted earlier
by you, by another plugin, by an earlier load of your plugin before a reload, or by the game at
startup (anything under `Content\Paks\`, including `~mods` and `LogicMods`, is mounted before any
plugin runs). The handle names the existing mount and nothing was mounted a second time. Treat
`r < 0` as failure and everything else as mounted.

##### Mounting from resources embedded in your DLL

The engine reads paks only through its own file layer, so there is no "mount from a buffer".
`MountResource` (and `MountMemory`, which it wraps) writes the bytes to
`ModLoader\PakCache\<YourPlugin>\<name>.pak` (plus `.utoc` / `.ucas`) and mounts from there. A hash
sidecar records what was written, so the next launch with the same embedded bytes skips the write.
A cached file that is currently mounted is never overwritten -- the engine holds it open -- so a
new build of your DLL with changed pak bytes logs a warning, returns the old mount, and takes
effect on the next launch.

1. Add a resource script to your project. Create `MyPlugin.rc` next to `plugin.cpp`:

   ```rc
   // MyPlugin.rc -- the three files of an IoStore mod, as raw data.
   // Paths are relative to the .rc file. Use RCDATA; the loader looks for
   // that type only.
   MYMOD_PAK  RCDATA "Pak\\MyMod.pak"
   MYMOD_UTOC RCDATA "Pak\\MyMod.utoc"
   MYMOD_UCAS RCDATA "Pak\\MyMod.ucas"
   ```

   and reference it from the `.vcxproj` (or add it through Solution Explorer -> Add ->
   Existing Item, which does the same):

   ```xml
   <ItemGroup>
     <ResourceCompile Include="MyPlugin.rc" />
   </ItemGroup>
   ```

2. Keep your module handle. The ExamplePlugin's `dllmain.cpp` already receives it:

   ```cpp
   HMODULE g_module = nullptr;

   BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
   {
       if (reason == DLL_PROCESS_ATTACH)
       {
           g_module = hModule;
           DisableThreadLibraryCalls(hModule);
       }
       return TRUE;
   }
   ```

3. Mount from `PluginInit`:

   ```cpp
   extern HMODULE g_module;
   static PluginPakHandle g_pak = nullptr;

   static void OnModActor(PluginPakHandle, void* actor, void* world, void*)
   {
       // Game thread, after the actor's BeginPlay. actor is an AActor*, world a UWorld*.
       LOG_INFO("ModActor up: %p", actor);
   }

   bool PluginInit(IPluginSelf* self)
   {
       IPluginPak* pak = self->hooks->Pak;
       if (!pak || !pak->IsAvailable())
           return true;

       PluginPakMountOptions opts = {};
       opts.order             = PLUGIN_PAK_ORDER_DEFAULT;
       opts.modActorClass     = "/Game/Mods/MyMod/ModActor.ModActor_C";   // optional, see below
       opts.onModActorSpawned = OnModActor;                                // optional
       opts.userData          = nullptr;

       PluginPakResult r = pak->MountResource(self, g_module,
                                              "MYMOD_PAK", "MYMOD_UTOC", "MYMOD_UCAS",
                                              "MyMod",        // cache base name; null = pak resource name
                                              &opts, &g_pak);
       if (r < 0)
       {
           LOG_ERROR("MountResource failed: %s", pak->ResultToString(r));
           return false;
       }
       return true;
   }
   ```

   Resource names are the string or decimal id the `.rc` used. Pass `nullptr` for both the utoc
   and ucas names to embed a legacy pak (both or neither). A `.ucas` can be hundreds of megabytes;
   it is mapped from your DLL rather than copied, and written to the cache once.

`MountMemory` is the same thing from buffers you already hold:

```cpp
PluginPakMemoryImage img = {};
img.name = "MyMod";
img.pak  = pakBytes;  img.pakSize  = pakLen;
img.utoc = utocBytes; img.utocSize = utocLen;      // optional, with ucas
img.ucas = ucasBytes; img.ucasSize = ucasLen;
pak->MountMemory(self, &img, &opts, &g_pak);        // buffers are only read during the call
```

##### Loading and spawning

```cpp
void* tex   = pak->LoadObject("/Game/Mods/MyMod/T_Icon.T_Icon");           // UObject*
void* cls   = pak->LoadClass("/Game/Mods/MyMod/BP_Turret.BP_Turret_C");    // UClass* -- note _C

PluginDebugVector  at  = { 1000.0, 2000.0, 300.0 };
PluginDebugRotator rot = { 0.0, 90.0, 0.0 };                                // pitch, yaw, roll
void* actor = pak->SpawnActor(cls, &at, &rot);                              // AActor*; nulls = origin
```

`LoadObject` / `LoadClass` wrap `StaticLoadObject`, so they return an object that is already loaded
as readily as one that is not. `SpawnActor` goes through
`UGameplayStatics::BeginDeferredActorSpawnFromClass` / `FinishSpawningActor` with `AlwaysSpawn`
collision handling, in the current world. The pointers are the SDK's `SDK::UObject*` /
`SDK::UClass*` / `SDK::AActor*`; `hooks->ObjectWalker` and `hooks->ObjectProperties` work on them
like any other object.

##### The ModActor convention

UE4SS's BPModLoader gives Blueprint mods a fixed entry point: a `ModActor` class in the mod's
folder, spawned into every world, with `PreBeginPlay` / `PostBeginPlay` events the mod implements.
`PluginPakMountOptions::modActorClass` does the same here. While the pak is mounted, every world
that begins play gets one instance of that class at the origin; `PreBeginPlay` is called before its
`BeginPlay` and `PostBeginPlay` after, when the class (or a parent) defines them. If a world is
already in play when you mount, the actor is spawned immediately. A Blueprint mod authored for
UE4SS's `LogicMods` folder therefore runs here unchanged: mount its pak and name its `ModActor_C`.

The class name stays with the mount across a reload of your plugin (it is content in the pak, not
code in your DLL); your callback pointer does not, and is set again by the options you pass when
you mount after reloading.

##### Ownership, unload and unmount

Every mount has an owner. The registry is keyed on the normalized absolute path, which is what
turns a second mount of the same file into `PLUGIN_PAK_ALREADY_MOUNTED` instead of a duplicate --
the engine itself would happily mount the same pak twice and serve whichever copy sorted first.

**Unloading a plugin does not unmount its paks.** The mount is marked orphaned (`ownerUnloaded` in
`PluginPakInfo`, `[unloaded]` in `pak list`) and stays as it was; the next mount of that path --
the same plugin after a reload, usually -- adopts it. This is deliberate: the engine cannot
un-load objects already created from a container. After `Unmount` they stay alive with their bulk
data (texture mips, audio, streamed LODs) unreachable, and the next streaming request into them is
undefined behaviour. The loader cannot see which live objects came from which container, so it
never decides that for you. Unmount only when nothing loaded from the pak is still referenced --
between sessions, never with a ModActor in the world -- and otherwise leave it mounted; a mounted
pak nobody reads costs nothing. **Do not `Unmount` in `PluginShutdown`.**

A plugin can only unmount its own mounts (`PLUGIN_PAK_NOT_OWNER` otherwise), and nobody can
unmount a pak the game mounted at startup. The console's `pak unmount` is the operator's override
for anything the loader mounted.

##### Threading

Mounting broadcasts `OnPakFileMounted2`, whose engine-side handlers only ever run on the game
thread, and loading and spawning are game-thread only outright. Every `IPluginPak` function runs
its work on the game thread: inline from `PluginInit` (the main thread is parked) or from a
game-thread callback; queued to the next tick and waited on for up to 10 seconds from anywhere
else, such as an ImGui panel callback. `PLUGIN_PAK_TIMEOUT` (or a null from the asset helpers)
means the request is **still queued**, not that it failed -- a later `IsMounted` /
`GetMountedInto` shows the result. Prefer `hooks->Engine->PostToGameThread` and calling from
there when you cannot afford to block.

##### Order

Paks are searched highest order first. The engine derives an order from the path when asked (3
under `Content\Paks`, 0 anywhere else), which would put a pak in your plugin folder below every
stock pak. `PLUGIN_PAK_ORDER_DEFAULT` therefore resolves to **100**, matching the engine's own
`_P` patch-pak convention, so a mod wins a file collision by default. Pass an explicit value to sit
elsewhere; a mod that only adds content does not care.

| Function | Returns |
|----------|---------|
| `IsAvailable()` | `false` when the engine entry points did not resolve on this build |
| `MountFile(self, path, options, &handle)` | `PluginPakResult`; `>= 0` is mounted |
| `MountMemory(self, image, options, &handle)` | same, via `ModLoader\PakCache\<plugin>\` |
| `MountResource(self, hModule, pakRes, utocRes, ucasRes, cacheName, options, &handle)` | same, from RCDATA resources |
| `Unmount(self, handle)` | `PLUGIN_PAK_OK`, `NOT_MOUNTED`, `NOT_OWNER`, ... |
| `IsMounted(path)` | `true` if the engine has it, whoever mounted it |
| `GetMountedInto(self, out, maxOut)` | total count (may exceed `maxOut`); every engine-mounted pak, with loader bookkeeping attached where there is any |
| `LoadObject(path)` / `LoadClass(path)` | `UObject*` / `UClass*` or null |
| `SpawnActor(class, location, rotation)` | `AActor*` or null; null location/rotation = origin/identity |
| `ResultToString(result)` | a short description for your log lines |

Results: `PLUGIN_PAK_OK` (0), `PLUGIN_PAK_ALREADY_MOUNTED` (1), and the negatives
`UNAVAILABLE`, `INVALID_ARGUMENT`, `FILE_NOT_FOUND`, `ENGINE_REFUSED` (the engine log's
`LogPakFile` says why), `CACHE_WRITE_FAILED`, `RESOURCE_NOT_FOUND`, `NOT_MOUNTED`, `NOT_OWNER`,
`TIMEOUT`, `FAULT`.

**Console:** `pak` lists every mounted pak with order, owner and file count; `pak mount <path>
[order]`, `pak unmount <#|path>`, `pak load <objectpath>`, `pak loadclass <classpath>` and
`pak spawn <classpath> [x y z]` (in front of the player when no coordinates are given) let you
exercise a container before writing any plugin code, and `pak spawnmesh <meshpath> [x y z]` drops
a static or skeletal mesh into the world on an engine carrier actor so a mesh in your pak can be
eyeballed without authoring a Blueprint for it. On the client, `pak widget <classpath> [zorder]`
puts a UMG widget class on the viewport with the cursor shown, and `pak widget close` takes it
down. Full guide: `PakLoading.md` in the mod loader repository.

---

## Interface Version Changelog

The loader refuses a plugin only when its declared `interfaceVersion` is above the loader's own `PLUGIN_INTERFACE_VERSION_MAX` (`PLUGIN_INTERFACE_VERSION_MIN` is not enforced). A plugin declares the lowest level it uses (see "Interface versioning" in the SDK README), so one built on a newer SDK still loads on older loaders. All interface structs are append-only, so older plugins still load without recompilation.

| Version | MIN bumped? | Changes |
|---------|-------------|---------|
| v1      | yes         | Initial flat `IPluginHooks`: `RegisterEngineInitCallback` |
| v2      | no          | Added `RegisterEngineShutdownCallback` / `Unregister` to `IPluginHooks` |
| v3      | no          | Replaced `std::vector` returns in `IPluginScanner` with caller-buffer API to fix cross-DLL heap corruption |
| v4      | no          | Added `FindXrefsToAddress`, `FindXrefsToAddressInModule`, `FindXrefsToAddressInMainModule` to `IPluginScanner` |
| v5      | no          | Added `EngineAlloc`, `EngineFree`, `IsEngineAllocatorAvailable` to `IPluginHooks` for safe FString/engine memory manipulation |
| v6      | no          | Added `RegisterAnyWorldBeginPlayCallback` / `Unregister` to `IPluginHooks` |
| v7      | no          | Added `RegisterSaveLoadedCallback` / `Unregister` to `IPluginHooks` |
| v8      | no          | Added `RegisterExperienceLoadCompleteCallback` / `Unregister` to `IPluginHooks` |
| v9      | no          | Added `RegisterEngineTickCallback` / `Unregister` to `IPluginHooks` |
| v10     | no          | Added `RegisterActorBeginPlayCallback` / `Unregister` to `IPluginHooks` |
| v11     | no          | Added `RegisterPlayerJoinedCallback` / `Unregister` to `IPluginHooks` |
| v12     | no          | Added `RegisterPlayerLeftCallback` / `Unregister` to `IPluginHooks` |
| v13     | --          | (skipped) |
| v14     | **yes**     | **ABI break.** Replaced all flat callbacks with typed sub-interface pointers. `IPluginHooks` now contains only group pointers (`Spawner`, `Hooks`, `Memory`, `Engine`, `World`, `Players`, `Actors`). Access via `hooks->Engine->RegisterOnInit(...)`. Added 10 named callback typedefs. MIN bumped to 14. |
| v15     | no          | Added `EModKey`, `EModKeyEvent`, `PluginKeybindCallback`, `IPluginInputEvents` and `hooks->Input` (client only, nullptr on server/generic). Also folded: `IModLoaderImGui` function table, `PluginImGuiRenderCallback`, `PluginPanelDesc`, `PanelHandle`, `PluginConfigChangedCallback`, `IPluginUIEvents` and `hooks->UI` (client only). `RegisterPanel` returns a `PanelHandle`; `SetPanelOpen`/`SetPanelClose` take a handle instead of a title string. |
| v16     | no          | Added `PluginWidgetDesc`, `WidgetHandle`, `RegisterWidget`, `UnregisterWidget`, `SetWidgetVisible` to `IPluginUIEvents` for always-on overlay windows. Added `PluginHUDPostRenderCallback`, `IPluginHUDEvents`, `hooks->HUD` (client only, nullptr on server/generic) with `RegisterOnPostRender` and `GetGatherPlayersDataAddress`. Extended `IPluginEngineEvents` with `GetStaticLoadObjectAddress()` (all builds). Byte patterns for `AHUD_PostRender`, `StaticLoadObject`, and `GatherPlayersData` moved from `Compass_Plugin` into the modloader's `scan_patterns.h`. |
| v17     | no          | Added `IPluginNetworkChannel` and `hooks->Network` (server + client builds; nullptr on generic). Typed packet routing between client and server by plugin name + type tag. Added `plugin_network_helpers.h` with `SendPacketToAllClients`, `SendPacketToPlayer`, `SendPacketToServer`, `OnReceive`, `OnServerReceive` template helpers. |
| v18     | no          | Extended `IPluginNetworkChannel` with `SendPacketToServer`, `RegisterServerMessageHandler`, `UnregisterServerMessageHandler`, `ExcludeFromBroadcast`, `UnexcludeFromBroadcast`. Added `PostToGameThread` to `IPluginEngineEvents` for safely dispatching work back to the game thread from any thread. |
| v19     | **yes**     | **ABI break.** Introduced `IPluginSelf` — a per-plugin identity and service bundle (`name`, `version`, `logger`, `config`, `scanner`, `hooks`). `PluginInit` signature changed from four separate pointers to `PluginInit(IPluginSelf* self)`. Removed `const char* pluginName` from all `IPluginLogger`, `IPluginConfig`, and `IPluginNetworkChannel` functions — replaced with `const IPluginSelf* self`. MIN bumped to 19. |
| v20     | no          | Added `RegisterOnBeforeWorldEndPlay` / `UnregisterOnBeforeWorldEndPlay` and `RegisterOnAfterWorldEndPlay` / `UnregisterOnAfterWorldEndPlay` to `IPluginWorldEvents`. Callback type: `PluginWorldEndPlayCallback(UWorld* world, const char* worldName)`. |
| v21     | no          | Added `IPluginNativePointers` and `hooks->NativePointers` (all builds). Exposes the resolved addresses of every function the modloader hooks internally so plugins can install secondary hooks or validate pattern scan results without re-scanning. |
| v22     | no          | Added `IPluginHttpServer` and `hooks->HttpServer` (server only; nullptr on client/generic). Provides static-file routes (`AddRoute`/`RemoveRoute`), raw-request filter hooks (`RegisterOnRawRequest`/`UnregisterOnRawRequest`), and raw-response routes (`AddRawRoute`/`RemoveRawRoute`). URL scheme: `/<pluginName>/<routeName>/...` (case-insensitive). Static files served from `<exe_dir>\Plugins\<pluginName>\<folderName>\`. |
| v23     | no          | SR game hotfix update; interface bump only, no API changes. |
| v24     | no          | Added scaling/metrics functions to `IModLoaderImGui` (`GetFontSize`, `GetTextLineHeight`, `GetTextLineHeightWithSpacing`, `GetFrameHeight`, `GetFrameHeightWithSpacing`, `CalcTextSize`, `SetWindowFontScale`, `GetContentRegionAvail`, `GetDisplaySize`). Added `PluginWindowHints` struct and `windowHints` field to `PluginWidgetDesc`. |
| v25-30  | --          | *(not individually documented in `plugin_interface.h`'s changelog comments -- likely quiet game-update-only bumps; MIN had reached 26 by the time v31 landed.)* |
| v31     | no          | Added `extra_window_flags` to `PluginWindowHints`, letting plugins OR additional `ImGuiWindowFlags` (e.g. `NoTitleBar`, `NoResize`) into a registered widget window. `0` = unchanged default behaviour. |
| v32     | no          | Added `IPluginClientSessionInfo` (client only, null on server/generic) -- `GetSessionOnlineMode`, `IsMultiplayer`, `IsServer`. *(Replaced by `IPluginNetModeInfo` in v36, see below.)* |
| v33     | no          | Added `pluginTarget` field to `PluginInfo`. Every plugin must now declare `PLUGIN_TARGET_CLIENT` or `PLUGIN_TARGET_SERVER`; the loader rejects plugins that don't match the current build target. |
| v34     | no          | Game update; interface bump only, no API changes. |
| v35     | no          | Added layout/sidebar functions to `IModLoaderImGui`: `BeginChild`/`EndChild`, style color/var push/pop, `PushItemWidth`/`PopItemWidth`, cursor X get/set, `BeginTable`/`TableNextColumn`/`EndTable`, `IsItemClicked`, `GetWindowWidth`/`GetWindowHeight`, `Dummy`. Wired up `SetWindowFontScale` (previously declared but not populated). Followed by a mass expansion of ~100 more `IModLoaderImGui` functions (window queries, scroll, groups, extended cursor control, all drag/slider variants, listbox, tab bar, menus, popups, tooltips, full table API, item state predicates, disabled regions, clip rect, mouse queries, color utilities, misc helpers). Also added `MakeTextKey` to `IPluginTextUtils` (trampoline for `FTextKey::FTextKey`, needed to build the `Namespace`/`Key` arguments `AsLocalizable_Advanced` requires). |
| v36     | no          | Replaced `IPluginClientSessionInfo` with `IPluginNetModeInfo` (`hooks->NetMode`, server + client, null on generic) -- network-mode queries via an AOB-resolved trampoline to `AActor::InternalGetNetMode`, exposed through the new `EPluginNetMode` enum. Added object/package lookup address resolvers to `IPluginEngineEvents`: `GetStaticFindObjectByPathAddress`, `GetStaticFindObjectByNameAddress`, `GetStaticFindObjectSafeByPathAddress`, `GetStaticFindObjectSafeByNameAddress`, `GetStaticFindObjectFastAddress`, `GetFindPackageAddress`, `GetPackageFullyLoadAddress`, `GetLoadPackageAddress`, `GetAssetDataFastGetAssetAddress`. |
| v37     | no          | Added `IPluginImGuiTextures` (`hooks->ImGuiTextures`, client only, null on server/generic). Load images from file, memory, raw RGBA, or a live `SDK::UTexture2D*`, and render via `Image`/`ImageButton` without direct D3D12 access. Up to 64 textures live at once. |
| v38     | no          | `IPluginImGuiTextures` texture slot cap raised 64 -> 2048. Added `GetFreeSlotCount()`, `GetCapacity()`. `Load*` functions now throw `std::out_of_range` when all slots are in use (previously returned `nullptr` silently). `LoadFromUTexture2D` now gates on `FD3D12Resource::DefaultResourceState` -- returns `nullptr` (no throw) while streaming is still in flight. |
| v39     | no          | All `Load*` functions now take a mandatory `name` parameter (logged on render and on load errors). `LoadFromUTexture2D` now copies the engine texture to a modloader-owned resource so the handle survives engine GC/eviction -- plugins must call `FreeTexture` when done; handles are no longer auto-expired each frame. |
| v40     | no          | Added `IPluginSplash` (`hooks->Splash`, client only, null on server/generic). Lets plugins push status/progress to the startup splash window during `PluginInit`: `SetStatus`, `SetProgress`, `SetSubStatus`, `SetSubProgress`, `ClearSubBar`. Safe to call from `PluginInit`; no-ops on server/generic. |
| v41     | no          | Added `AcquireSplashHold` / `ReleaseSplashHold` to `IPluginSplash`. Lets a plugin that calls `PostToGameThread` during `PluginInit` keep the splash open until that async work completes. The init thread waits up to 30s for all holds to drain before closing the splash. |
| v42     | no          | Game update; interface bump only, no API changes. |
| v43     | no          | Added `IPluginUIEvents::RegisterOnPanelWindowClosed` / `UnregisterOnPanelWindowClosed` -- fires `PluginPanelClosedCallback(handle)` when a panel window is closed (titlebar X or `SetPanelClose`). Added `IPluginUIEvents::AcquireInputCapture` / `ReleaseInputCapture` -- lets any plugin request that the modloader suppress game mouse/keyboard input, independent of panel/widget state. Reference-counted via opaque tokens; input stays suppressed until every acquired token is released. |
| v44     | no          | Added `IPluginCraftingEvents` (`hooks->Crafting`) -- `RegisterOnCraftingFinished` / `UnregisterOnCraftingFinished`, fired whenever any crafting building (Crafter, Forge, Refinery, Factory, Assembler, Exporter, FoodProcessor, ItemPrinter, etc.) finishes crafting an item. Callback receives the crafter, its crafting component (may be null), and its Mass entity handle index/serial. Added `CraftingFinished()` to `IPluginNativePointers`. Appended at the end of `IPluginHooks` to preserve layout for v42/v43 plugins. |
| v45     | no          | `IPluginImGuiTextures` texture slot cap raised 2048 -> 4096. Textures are now shared and refcounted by name (case-insensitive): a `Load*` call matching an already-loaded, in-use texture reuses the existing GPU resource and increments its refcount instead of creating a new copy. Every successful `Load*` call must still be paired with exactly one `FreeTexture` call; the resource is only released once the refcount reaches zero. |
| v46     | **yes**     | Game update; MIN/MAX both bumped to 46. |
| v47     | no          | Added `IPluginObjectWalker` (`hooks->ObjectWalker`, all builds) -- walks `SDK::UObject::GObjects` on demand, finds objects by class/object name, and invokes a `UFunction` on one by name via `ProcessEvent`. On-demand only (no hook into UObject construction); callers must trigger a walk and cache results. `WalkAllObjectsInto`/`FindObjectsByClassNameInto`/`FindObjectsByNameInto` fill a plugin-owned `PluginObjectInfo` buffer (no allocation crosses the DLL boundary) and return the total match count, which may exceed `capacity` if truncated. Each also takes a `PluginObjectLookupMode` (`Both`/`InstanceOnly`/`CDOOnly`) to filter `ClassDefaultObject`/`ArchetypeObject` entries out of `GObjects` without the caller needing to know raw `EObjectFlags` bit values. `PluginObjectInfo.className`/`objectName` are fixed-size char buffers, not pointers, since the array is read after the call returns. `InvokeUFunctionByName`/`InvokeResolvedUFunction` perform no parameter marshaling -- `paramsBuffer` must already match the target UFunction's native Params layout. Also added `IPluginDelegateHook` (`hooks->Delegate`, all builds) -- splices a synthetic UFunction into an existing UE5 multicast delegate (e.g. `OnAfterSave`) so plugins can react to it without a dedicated modloader-side hook module. Never touches a real `UClass`'s function table, so other code resolving the same function name by name is unaffected. Multiple concurrent hooks, including several on the same delegate, are supported via opaque `DelegateHookHandle` values. Callbacks are parameterless (`userContext` only). Also added `IPluginObjectProperties` (`hooks->ObjectProperties`, all builds) -- resolves a `UPROPERTY`/`FProperty` by class name + property name (walks the class's reflected property list + `SuperStruct` chain) and reads/writes it through typed accessors (`GetBoolProperty`/`GetIntProperty`/`GetFloatProperty`/`GetObjectProperty` + setters, `GetStringProperty`/`GetNameProperty` read-only, `GetPropertyRawPtr` escape hatch). Because the property's offset is resolved fresh against the running build's reflection metadata on every call, a game update that reshuffles struct layout does not require recompiling a plugin that goes through this interface -- only the property's *name* needs to stay the same. Does not cover plain native C++ members with no `UPROPERTY` entry. All three structs appended at the end of `IPluginHooks`. |
| v48     | no          | Added `ImDrawList` direct-drawing access to `IModLoaderImGui`, appended at the end of the struct so existing v34+ plugins keep working unchanged. `GetWindowDrawList`/`GetBackgroundDrawList`/`GetForegroundDrawList` return an opaque `PluginDrawList` (== `ImDrawList*`) handle valid for the **current frame only** -- never cache it. Covers shape primitives (`DL_AddLine`, `DL_AddRect(Filled)`, `DL_AddRectFilledMultiColor`, `DL_AddQuad(Filled)`, `DL_AddTriangle(Filled)`, `DL_AddCircle(Filled)`, `DL_AddNgon(Filled)`, `DL_AddEllipse(Filled)`), text (`DL_AddText`, `DL_AddTextSized`), curves and polys (`DL_AddPolyline`, `DL_AddConvexPolyFilled`, `DL_AddBezierCubic`, `DL_AddBezierQuadratic`), images via the existing `PluginTextureHandle` (`DL_AddImage`, `DL_AddImageQuad`, `DL_AddImageRounded`), the stateful `DL_Path*` builder API, and a draw-list-local clip rect stack. Colors are packed `0xAABBGGRR` `ImU32` values -- build them with the existing `GetColorU32FromVec4`/`GetColorU32FromCol` helpers. |
| v49     | **yes**     | **Breaking signature change.** `IPluginUIEvents::RegisterOnConfigChanged` / `UnregisterOnConfigChanged` now take a leading `const IPluginSelf* self` parameter, matching the self-first convention already used by `IPluginLogger` and `IPluginConfig`. Pass the pointer received in `PluginInit`. The modloader uses it to scope `FireConfigChanged`, so a plugin's callback now fires only for edits to its own config file instead of broadcasting every plugin's config changes to every listener. MIN bumped to 49. |
| v50     | no          | Added `IPluginDebugDraw`, reached as `hooks->HUD->DebugDraw` (client only -- the whole HUD interface is null on server/generic). Reimplements all sixteen `UKismetSystemLibrary::DrawDebug*` nodes, which are dead on shipping builds: `ENABLE_DRAW_DEBUG` is 0, so every body compiled away to nothing and only the `exec` thunks survive, parsing their parameters off the `FFrame` and returning without drawing. The `DrawDebugType` pin on the trace nodes is inert for the same reason. The renderer is still alive -- `UWorld::LineBatchers[4]` (all four `NewObject`'d and registered by `UWorld::UpdateWorldComponents`) and `ULineBatchComponent::DrawLines` -- so the modloader builds the same geometry and hands it to the engine's own batchers. Covers `DrawLine`, `DrawPoint`, `DrawCircle`, `DrawSphere`, `DrawBox`, `DrawCapsule`, `DrawCylinder`, `DrawConeInDegrees`, `DrawArrow`, `DrawCoordinateSystem`, `DrawPlane`, `DrawFrustum`, `DrawCamera` (both an `ACameraActor*` form and a location/rotation/FOV form), `DrawString`, `DrawFloatHistoryTransform`, `DrawFloatHistoryLocation`, plus `FlushPersistentLines` and `ClearAllStrings`. Callable from any thread -- the wrappers copy every argument and defer to the game thread when needed, so drawing from an ImGui panel callback (which runs on the render thread) just works. Two primitives deviate from the engine because only `DrawLines` survived as an out-of-line function: `DrawPoint` is a three-axis cross, and `DrawPlane` / the float-history graphs draw outlines instead of filled quads. The new field is appended at the end of `IPluginHUDEvents` and all the geometry structs are new, so nothing existing shifts: MIN remains 49. |
| v51     | no          | Added `IPluginUIEvents::AcquireInputPassthrough` / `ReleaseInputPassthrough` -- a cooperative counterpart to the v43 capture tokens. A capture token is all-or-nothing and freezes the game entirely, which is wrong for an always-on widget UI the player is meant to keep playing underneath. A passthrough token feeds ImGui every message and lets it draw and own the cursor, but only cuts the game out of the input classes ImGui actually wants that frame -- mouse while the cursor is over an ImGui window (`io.WantCaptureMouse`), keyboard while a text field has focus (`io.WantCaptureKeyboard`/`WantTextInput`). Everything else, including the `WM_INPUT` raw-mouse deltas UE5 uses for camera look, still reaches the game. Exclusive capture always wins, so behaviour with any modloader window, plugin panel or v43 token active is unchanged. Appended at the end of `IPluginUIEvents`: MIN remains 49. |
| v52     | no          | Added `IModLoaderImGui::GetMouseWheel` / `GetMouseWheelH`. The v36 mouse query block covered buttons, position, dragging and hovering but never the wheel, so a plugin drawing its own scrollable or zoomable surface had no way to read it -- ImGui consumes the `WM_MOUSEWHEEL` itself. Both return the per-frame delta straight off `ImGuiIO`, one notch = 1.0. Appended to the (append-only) function table. |
| v53     | no          | `IPluginNetworkChannel` now works on a **listen host** (a client build hosting the session). `SendPacketToClient`, `SendPacketToAllClients`, `RegisterServerMessageHandler` and `ExcludeFromBroadcast` used to be unconditional no-ops on client builds. Authority is a runtime property, not a build-time one, so all four are now real on client builds and gated per call on the net mode. **Behaviour change, no layout change:** `IsServer()` now reports net authority rather than "was this the server build" -- true on a listen host, false on a pure client and in Standalone. Use `PluginInfo::pluginTarget` if you meant "which DLL am I in", or `hooks->NetMode->GetNetMode()` for the full four-way answer. On a listen host both send functions skip the host's own player controller (an RPC aimed at it executes in-process and would arrive twice). |
| v54     | no          | Plugin networking moved onto the Unreal **control channel**; the previous transport was deleted, not deprecated. Envelopes used to ride two game RPCs (`ClientSaveStringToTxt`, `ServerExecuteConsoleCommand`); both hooks are gone. `IPluginNetworkChannel` is unchanged in shape and behaves the same from a plugin's point of view. Two observable consequences: `IPluginNativePointers::ClientMessageExec` is now **always** `nullptr` on every build (the field is kept so the struct layout does not shift), and there is no fallback transport -- every peer in a session must run a loader whose control-channel patterns resolved, which is why those patterns are *required* at preflight. |
| v55     | no          | Server->client sends are now gated on a **client plugin manifest**. A joining client reports every plugin it has loaded with versions; the authority records that per connection and delivers a packet from plugin P version V only to clients that reported P at exactly V. No signature changed. `SendPacketToAllClients` therefore no longer means "every client" -- it means every client that has your plugin at your exact version, and a version bump on one side silently stops delivery (which is the point: two builds disagreeing about their own packet layout is the failure this prevents). A client that has not yet reported receives nothing. Inspect it all with the `clients` console command. |
| v56     | no          | **Handshake before the wire, and a client-ready signal.** A client used to send its manifest unprompted the moment it had a world; on a server not running the loader that control bunch is an unrecognised message type, and the engine closes the connection -- so joining a vanilla server with the loader installed disconnected you. The authority now greets each joining client through `APlayerController::ClientMessage` (an ordinary replicated RPC that does nothing on a loader-less client), and nothing goes on the control channel in either direction until that greeting has been seen. What plugins see is that a client is "ready" at a defined moment, and it is **later** than player-join: `IsClientReady(pc, self)` is exactly the predicate `SendPacketToClient` gates on, and `RegisterClientReadyCallback` fires once per client per plugin when it becomes true -- send join-time state from there, **not** from a player-joined hook. `IsServerReady` / `RegisterServerReadyCallback` are the client-side mirror. The loader deliberately does not buffer and replay packets sent before a peer is ready; sends to a peer that is not ready are dropped and warn once per plugin per connection. |
| v57-61  | --          | *(not individually documented in `plugin_interface.h` -- game-update-only bumps.)* |
| v62     | **yes**     | **ABI break. MIN and MAX both move to 62 -- every plugin must be rebuilt.** AOB scanning moved into its own load phase and out of `IPluginSelf`. `IPluginSelf::scanner` and `IPluginScanner` are **gone** (a plugin built against v61 reads `self->hooks` out of what is now a shorter struct). New optional export `OnPluginLoadHooks(IPluginSelf*, IPluginHookScanner*)`, called after `GetPluginInfo` and before `PluginInit`, is the only context in which a plugin may pattern scan; the table refuses calls made outside it. `Resolve*` names each address, and **any miss refuses the plugin** -- required vs optional is a label on the failure report, not a lighter verdict. The loader skips `PluginInit`, frees the DLL, and lists the miss in a popup (client) and in the `hookfailures` console command (both). `self->hooks` is null for the duration of the event on purpose: resolve there, install in `PluginInit`. See [Pattern Scanning](#pattern-scanning----onpluginloadhooks--ipluginhookscanner). |
| v63     | no          | Added `IPluginConsole` (`hooks->Console`, all builds) -- `ModConsole` command registration and output sinks. `RegisterCommand` adds a named command with aliases, `help`/`usage` text, an opaque `userData` and a `gameThread` flag that runs the handler on the next engine tick; the handler receives the arguments as a `const char* const* argv` / `int argc` pair (whitespace-split, `"quoted runs"` collapsed) and writes typed, line-oriented output through an opaque `PluginConsoleSink` (`Write`/`Printf`/`Clear`, kinds `Output`/`Notice`/`Error`). `Execute` runs any command line -- yours, another plugin's, or a built-in -- and delivers its output to your own callback instead of a console window, which is what makes a command's result available to something that is not a person looking at a screen (an RCON bridge, an HTTP route); every console function in the game's own server dump returns `void`, and the only text-returning path is client-only. Sinks are valid only inside the call they were handed to; unregister in `PluginShutdown` (the loader also drops a plugin's commands before freeing its DLL, and re-validates a queued handler before calling it); a `gameThread` command's output arrives on the game thread. Names are case-insensitive and global, and `RegisterCommand` returns `false` rather than shadowing a built-in or another plugin's command. Appended at the end of `IPluginHooks`: MIN remains 62. |
| v64     | no          | Added `IPluginGameMenu` (`hooks->GameMenu`, client only, null on server/generic) -- rows in the game's own main menu and pause menu (`AddEntry` / `RemoveEntry` / `RemoveAllEntries` / `IsAvailable`), built from the menu's own button class next to the loader's MOD LOADER row. `onClick` runs on the game thread; remove entries in `PluginShutdown`. `IsAvailable()` can be `false` (two optional AOB patterns). Appended at the end of `IPluginHooks`: MIN remains 63. |
| v65     | no          | Game update; interface bump only, no API changes. |
| v66     | no          | Game update; interface bump only, no API changes. |
| v67     | no          | Added `IPluginPak` (`hooks->Pak`, all builds) -- runtime pak mounting and asset loading. `MountFile` / `MountMemory` / `MountResource` mount a `.pak` (and the `.utoc`/`.ucas` IoStore container beside it) through the engine's own `FCoreDelegates::MountPak` handler; a registry keyed on the path returns `PLUGIN_PAK_ALREADY_MOUNTED` (a success) instead of mounting anything twice, and adopts mounts orphaned by a plugin unload. Memory/resource paks are written once to `ModLoader\PakCache\<plugin>\` with a hash sidecar. `LoadObject` / `LoadClass` wrap `StaticLoadObject`; `SpawnActor` spawns a class in the current world; `modActorClass` in the mount options spawns a Blueprint class in every world that begins play with `PreBeginPlay` / `PostBeginPlay` (the UE4SS BPModLoader convention). Plugin unload never unmounts; `Unmount` is the caller's risk while objects from the pak are alive. All calls run on the game thread (inline from `PluginInit`, queued and waited on elsewhere). This game is IoStore: a bare `.pak` of `.uasset`s mounts and loads nothing. `PLUGIN_PAK_ORDER_DEFAULT` resolves to 100. Appended at the end of `IPluginHooks`: MIN remains 66. |
| v68     | no          | **Typed and unique pattern scanning, plus a behaviour change that reaches older plugins.** Added `PluginScanKind`, `PluginScanFlags`, `PluginScanRequest` and `IPluginHookScanner::Resolve`, appended at the bottom of the struct so MIN stays at 66 and existing plugins compile unchanged. A pattern must now match **exactly once** -- a second match refuses the plugin, where previously the first match won silently and was memoized into `scan_cache.ini`. `Resolve` additionally checks the resolved address against the executable's structure (`FUNCTION_START` against the `.pdata` exception directory and a 14-byte minimum so a detour fits, `IN_FUNCTION`, `CODE`, `DATA`, `VTABLE`, or `ANY` to opt out); `PLUGIN_SCAN_UNSPECIFIED` is 0 and is refused, so a request that forgets to declare a kind gets a message rather than the weakest check. `resultOffset` shifts the match before the kind check; `followRel32At` (with `PLUGIN_SCAN_FLAG_FOLLOW_REL32`) decodes an `E8`/`E9` and resolves to its target, which then gets the kind check too. Failure reports now list every match with its section, its containing function and its symbol if a PDB is present. Scans read through the loader's own hooks, so a pattern anchored on an already-hooked function still matches and a pattern containing `FF 25 00 00 00 00` no longer matches the loader's stubs. `hooks->Hooks->Install` gained multi-owner chaining: several owners can hook one address, `original` is a loader thunk that calls the next link, and `Remove` restores the original bytes only when the last link goes. The four pre-existing `Resolve*` entry points still work, scanning with `PLUGIN_SCAN_ANY`. MIN remains 66. |
| v69     | no          | Added `IPluginConsole::ExecuteWithEngine`, appended at the bottom of `IPluginConsole`. `Execute` only runs registered commands, so a plugin bridging a remote console (RCON, an HTTP route) could not reach cvars, `log`, or the `CrRepGraph.*` / `Net.*` families. `ExecuteWithEngine` takes a line exactly as typed into the `-console` window -- registry first, engine otherwise, leading `!` for engine-only -- and runs **every** command on the game thread, so both callbacks always fire from there. An unknown command is an `Error` line; `false` means only a null/empty argument. `Execute` is unchanged (a v63 plugin may rely on its `false` meaning "not a registered command"). See [hooks->Console](#hooks-console). MIN remains 66. |
| v70     | **yes**     | **Mouse wheel input, and `FreeTexture` made safe to call at any time.** Added `PluginWheelModifiers`, `PluginMouseWheelEvent`, `PluginMouseWheelCallback` and `IPluginInputEvents::RegisterMouseWheel` / `UnregisterMouseWheel` (appended at the bottom of `IPluginInputEvents`). Handlers see the wheel during normal gameplay -- not only while a ModLoader window has capture, which is all `GetMouseWheel` could offer -- with sided modifiers, raw and notch deltas for both axes and the cursor position, and can return `true` to consume the event so the game never sees it. Handlers run on the game thread in registration order; the first `true` stops the chain; registrations are dropped on unload/reload. See [hooks->Input](#hooks-input). **Behaviour change (loader-side, reaches older plugins too):** `IPluginImGuiTextures::FreeTexture` now retires the texture -- it stops drawing at once, and the resource and slot are released only after the GPU has finished every frame that could have drawn them. Freeing on the spot raced the render thread and could GPU-fault. A freed slot becomes reusable a frame or two later. See [hooks->ImGuiTextures](#hooks-imguitextures). The additions themselves are layout-safe, but MIN was then raised to 70, so **every plugin must be rebuilt against the v70 header**. |
| v71     | no          | **Read-only UI state and two config entry types.** Added `IPluginGameMenu::IsPauseMenuOpen`, `IPluginUIEvents::IsOverlayOpen`, `IModLoaderImGui::IsKeyPressed` (a Win32 virtual-key code, readable while a text field has focus), `PluginWindowFlags_PauseMenuMouseInputs` (a widget that takes the mouse while the pause menu is open), and `ConfigValueType::Choice` / `ConfigValueType::Hidden` (see [Config System](#config-system-plugin_configh-pattern)). Appended at the bottom of each struct or enum: MIN remains 70. |
| v72     | no          | **Per-build locators, field requests and the Game-SDK globals**, so one plugin build can run on several game builds. Added `PluginScanCandidate` and, appended to `PluginScanRequest`, `candidates` / `candidateCount`: the locators a plugin knows for one hookName on other game builds. The loader uses the row for the running changelist; with none, it accepts only an address every locator that matches agrees on (see [Locators for other game builds](#locators-for-other-game-builds)). Added `PluginFieldRequest`, `PluginFieldCandidate`, `PluginFieldResult` and `IPluginHookScanner::ResolveField` (the offset of a game-class member on the running build), and `PluginSdkGlobals` / `IPluginEngineEvents::GetSdkGlobals`. Added `PLUGIN_SCAN_FLAG_MAP_KEY`: `hookName` names a key in the loader's own version map, and `pattern` and `candidates` become the plugin's fallback (see [Map keys](#map-keys-plugin_scan_flag_map_key)). Added `IPluginInputEvents::IsKeyHeld` (polls a keybind name; aware of window focus and text fields; see [hooks->Input](#hooks-input)) and `IPluginEngineEvents::IsGameThread` (see [hooks->Engine](#hooks-engine)). The SDK's `plugin_map.h` and `plugin_version_map.h` fill these requests (see [SDK helpers](#sdk-helpers-plugin_maph-plugin_version_maph)). Its own version because v71 loaders exist without these slots: a v71 loader refuses a v72 plugin and lists it as **Needs loader**, instead of letting it call past the end of a table. MIN remains 70. |
| v73     | no          | **Features, and load/unload settings.** Added `IPluginHookScanner::DeclareFeature` and `PluginFeatureDesc`: a miss on a feature's key turns that feature off instead of refusing the plugin. A plugin states when it may be loaded and unloaded while the game runs (`PluginLoadSetting` / `PluginUnloadSetting` in `PluginInfo::mapFlags`) and can mark itself busy with `IPluginEngineEvents::SetBusyReason`. MIN remains 70. |
| v74     | no          | **Size the next ImGui window, the game's UI state, and a reflected size.** Added `IModLoaderImGui::SetNextWindowSize` / `SetNextWindowSizeConstraints` and the `PluginWindowFlags_AlwaysAutoResize` / `PluginCond_*` constants (appended at the bottom of `IModLoaderImGui`), `PluginUIState` with `IPluginGameMenu::GetUIState` / `RegisterOnUIStateChanged` / `UnregisterOnUIStateChanged`, and `PLUGIN_FIELD_ANY_SIZE`, a flag on a reflected `PluginFieldRequest` that takes whatever size the game reflects. MIN remains 70. |
| v75     | no          | **Panel title-bar buttons and collapse, and mouse over the game's menus.** `PluginPanelDesc` gained `titleBarFn` (appended at the end), an optional callback run inside the title bar the loader draws for the panel. `IPluginUIEvents` gained `IsPanelCollapsed` and `SetPanelCollapsed` (appended at the bottom). Added `PluginWindowFlags_MenuMouseWhereUncovered`, a loader-only widget flag that takes the mouse only where no widget of the game's menu is under the cursor. See [hooks->UI](#hooks-ui). The loader reads `titleBarFn` only from a plugin that declares 75 or later; a v74 loader refuses a v75 plugin. MIN remains 70. |
| v77     | no          | **Image library (loader 1.24.0 or newer).** `IPluginHooks` gained `Images` (`IPluginImages`, client only, null on server/generic), appended at the end: `Item`, `Path`, `FromTexture`, `Get`, `State`, `UseSets`, `Canonical` and `GetSized`, which returns a copy of an image made for the exact pixel size you draw it at. `include/plugin_images.h` draws images through it. See [Drawing library images](#drawing-library-images-plugin_imagesh). Plugins using these features must declare 77 or later; a loader older than the declared interface rejects the plugin. MIN remains 70. |
| v78     | no          | **Bulk textured triangles (ModLoader 1.25.0 or newer).** Appended `DL_AddTexturedTriangles` and its `PluginDrawVertex`, `PluginDrawIndex` and `PluginDrawResult` types to `IModLoaderImGui` without changing the existing table prefix. See the direct draw list section above for its batch, texture, buffer and callback requirements. Plugins declaring 78 are rejected by older loaders, including 1.24.0. Plugins not using v78 features may deliberately declare 77 (including for image-library use) or 75 (when they use neither v77 nor v78 features). MIN remains 70. |
| v79     | no          | **Host rules (ModLoader 1.27.0 or newer).** `IPluginHooks` gained `HostRules` (`IPluginHostRules`), appended after `Images`: a server plugin decides, player by player, which mod features a client may use. Below 79 the pointer does not exist, so a plugin that uses it declares 79. MIN remains 70. |
| v80     | no          | **Registry, server address, and the optional host-info export (ModLoader 1.28.0 or newer).** `IPluginHooks` gained `Registry` (`IPluginRegistry`: `GetPluginVersion`, `GetDeclaredFeatures`, `GetFeatureCatalog`) after `HostRules`, and `IPluginNetworkChannel` gained `GetServerAddress` after `UnregisterServerReadyCallback`. A new optional export, `PluginSetHostInfo` (`PLUGIN_EXPORT_HOST_INFO()`), lets the loader tell a plugin its own level; with `PLUGIN_OPTIONAL_INTERFACE` and the `PluginOpt...` accessors a plugin that declares a lower need can use these members when the loader has them. See the README, "A newer member only when the loader has it". MIN remains 70. |
| v81     | no          | **Host rules state.** `IPluginNetworkChannel::GetHostRulesState`, appended after `GetServerAddress`: whether the joined server's rule set is in effect on the plugins' feature flags. Reach it with `PluginOptHostRulesState`. |
| v82     | no          | **Denied by the host.** `IPluginNetworkChannel::IsDeniedByHost`, appended after `GetHostRulesState`: whether the joined server has turned this plugin off as a whole. Reach it with `PluginOptHostDenied`. |
| v83     | no          | **Sends that name their target plugin, and a hook flag.** `SendPacketToServerPlugin` and `SendPacketToClientPlugin`, appended to `IPluginNetworkChannel`; reach them with `PluginOptSendToServerPlugin` and `PluginOptSendToClientPlugin`. Also the `PluginInfo::mapFlags` bit `PLUGIN_HANDLES_HOST_DENY`: while a server has a plugin turned off as a whole, the loader skips its hooks unless it sets the bit. See [When a server turns your plugin off](#when-a-server-turns-your-plugin-off). |
| v84     | no          | **Blueprint function lookup.** `PluginSdkGlobals::findFunctionByName`, appended after `gworld`: the address of the engine's `UClass::FindFunctionByName` on the running build, so a plugin's Game SDK can look up its Blueprint events on any build the version object map has a row for. Read it only when `structSize` covers it. No earlier member moves. |
| v85     | no          | **Plugin settings.** `IPluginConfig::RegisterOnChanged` and `UnregisterOnChanged`, appended after `ValidateConfig`, tell a plugin when one of its own settings is changed through the ModLoader. `IPluginHooks` gained `ConfigAdmin` (`IPluginConfigAdmin`), appended after `Registry`: it lists, reads and changes the settings running plugins declare. Both are on every build. Reach them with `PluginOptConfigOnChanged`, `PluginOptConfigOffChanged` and `PluginOptConfigAdmin`. No earlier member moves. |

The current `PLUGIN_INTERFACE_VERSION_MIN` is **70** and `PLUGIN_INTERFACE_VERSION_MAX` is **85** (see `plugin_interface.h` for the authoritative value and full per-version changelog comments).

A plugin declares **`PLUGIN_DECLARED_INTERFACE`**, which is the level set by `PLUGIN_NEEDS_INTERFACE` in its project (75 when unset). The header hides every member above that level, so the compiler tells you when a member needs a newer ModLoader: ModLoader 1.24.0 or newer for 77 (image library), 1.25.0 for 78, 1.27.0 for 79; older loaders reject a plugin declaring more than their own maximum. A plugin that uses nothing above 75 loads on ModLoader 1.23.0 and later.

---

## Troubleshooting

### Plugin Not Loading

- Verify the DLL is in `Plugins/` and exports all three functions (`GetPluginInfo`, `PluginInit`, `PluginShutdown`).
- Check that `interfaceVersion` in `PluginInfo` is `PLUGIN_DECLARED_INTERFACE` and not above the loader's maximum. A loader older than the declared level refuses the plugin and logs "Plugin interface version N is newer than this loader supports".
- Check `Plugins/logs/modloader.log` for initialization errors.
- Ensure the DLL was built for the matching configuration (client/server).

### Pattern Not Found, Not Unique, or the Wrong Kind

Since v68 a resolve fails in three distinct ways, and the report says which. Read it before
touching the pattern -- it lists every match with its section and containing function.

- **Not found.** Verify the pattern against a disassembler (IDA, Ghidra, x64dbg). Game updates
  change binary layouts. Check that client-only patterns are not scanned in a server build.
- **Not unique.** The pattern matched more than once, which refuses the plugin. Lengthen it or
  anchor it on something more distinctive; the report gives you every match as an RVA you can paste
  straight into a disassembler. Do not assume the lowest address is the right one -- that is exactly
  the guess v68 exists to stop.
- **Wrong kind.** It matched once, but the address is not what you declared. If the report says it
  landed *N* bytes inside a function, either shorten the pattern or set `resultOffset` to `-N`. If
  it says there is no unwind entry, you may be looking at a hand-written thunk -- use
  `PLUGIN_SCAN_CODE` rather than `PLUGIN_SCAN_FUNCTION_START`.

You do **not** need to account for the loader's own hooks: scans read through them, so a pattern
anchored on an already-hooked function still matches.

`FindAllPatternsInMainModule` remains available for exploring by hand, but note that it sees the
live image (hooks included) and records nothing -- `Resolve` is what produces a report.

### Hook Crashes

- Ensure the calling convention is correct (`__fastcall` for most UE5 member functions on x64).
- Verify the function signature matches exactly (parameter count and types).
- Always call the original function pointer from the detour (unless intentionally blocking).
- Wrap hook bodies in SEH (`__try` / `__except`) for crash isolation.

### Client-Only Interface is Null

- `hooks->Input`, `hooks->UI`, and `hooks->HUD` are always `nullptr` on server and generic builds.
- `hooks->Network` is always `nullptr` on generic builds (available on both client and server).
- Always null-check before using these pointers.
- If your plugin targets both client and server, guard client-only code with a null check, not with `#ifdef`.

### Config Not Saving

- Ensure `Plugins/config/` exists (created automatically on first run).
- Check file write permissions in the game directory.

### MSVC Static Local Initialization Error (C2065)

- MSVC can misparse `static T var = ComplexExpression()` inside a namespace function.
- Promote the static to module scope with a separate `bool g_scanned = false` sentinel and check it manually.

---

## Contributing

1. Fork the repository.
2. Create a `feat/<name>` or `fix/<name>` branch from `main` (see [Branches](#branches)).
3. Follow existing code style: tabs for indentation, existing naming conventions (`g_` for module statics, `s_` for function statics).
4. Add logging to all significant code paths.
5. Test with Debug and Release builds for both Client and Server configurations.
6. Submit a pull request.

### Branches

- `main` is the released code.
- `feat/<name>` and `fix/<name>` each hold one change.
- `rc/<version>` (for example `rc/1.24`) is the release candidate for a version. It is what gets tested and then released.
- There is no `develop` branch. Old `rc/*-next` branches (`rc/loader-next`, `rc/sdk-next`) are dead; don't use them.

Start every change on its own `feat/` or `fix/` branch from `main`. It reaches `main` through the `rc/<version>` branch when that version is released.

---

## License

This project is provided as-is for educational purposes.
