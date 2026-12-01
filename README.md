# StarRupture Plugin SDK

Everything you need to build plugins for the [StarRupture ModLoader](https://github.com/AlienXAXS/StarRupture-ModLoader) — without forking or building the modloader itself.

Making one DLL run on every game build? Start with [MultiVersionGuide.md](MultiVersionGuide.md).

## What's in this repo

| Path | Description |
|---|---|
| `include/plugin_interface.h` | The full plugin API — interfaces, callbacks, enums |
| `include/plugin_network_helpers.h` | Typed helpers for sending and receiving network packets |
| `include/plugin_map.h` | Helpers for game functions, members and globals from the loader's version map (v72) |
| `include/plugin_version_map.h` | `plugin_map.h` plus the plugin's own rows from a generated `version_map.generated.h` |
| `include/object_ref.h` | `ObjectRef<T>`: a UObject reference that is safe to keep past the tick it was read on |
| `include/item_icons.h` | `ItemIcons::Loader`: loads item icons the first time they are drawn, a few per tick (`icon_requests.h` is its request queue) |
| `include/plugin_images.h` | `PluginImages::Image`: draws an image from the loader's image library, or reserves its space while it loads (interface 77, loader 1.24.0 or newer) |
| `include/plugin_waypoint.h` | `PluginWaypoint::Waypoint`: a small window with an arrow and a distance that points the player at a target; `Math::` has the bearing and distance arithmetic alone |
| `include/plugin_go_to_item.h` | `GoToItem::GetIfOn()`: calls the Go to Item plugin to track items and places, and tells you when to hide your Go button. Version 3 adds the search list (`SearchRows`) and ticking single locations. Game thread only |
| `include/plugin_go_to_item_rows.h` | Draws Go to Item's search rows, location lists and search field with the loader's ImGui, so your list looks like Go to Item's own (needs `plugin_go_to_item.h` for the data) |
| `PluginGameBuild.props` | Defines `PLUGIN_GAME_BUILT_CL` from the build_cl.txt of the Game-SDK headers a plugin compiles against (a stale pin only warns); import it from a plugin's `Shared.props` |
| `ExamplePlugin/` | Minimal starter plugin — copy, rename, and go |
| `StarRupture SDK/` | Dumper-7 generated UE5 SDK headers (Client + Server + Generic) |
| `Shared.props` | MSBuild properties for SDK paths and build configs |
| `MultiVersionGuide.md` | One page: make a plugin run on every game build, and get rows added to the version map |
| `PluginDevelopment.md` | Full API reference and developer guide |

## Quick start

1. **Download `dwmapi.dll`** from the [latest release](../../releases/latest) — pick Client or Server depending on your target
2. **Clone this repo** with `git clone --recursive`, so the `StarRupture SDK` submodule comes with it
3. **Copy `ExamplePlugin/` to a new folder**, rename it, and update the project name/GUID in the `.vcxproj`
4. **Add your project to `StarRupture-Plugin-SDK.sln`** (or create your own `.sln`)
5. **Build** using Visual Studio 2022 with the `Client Release` or `Server Release` configuration
6. Drop your `.dll` into `Binaries\Win64\Plugins\` alongside `dwmapi.dll` and launch the game

Plugins in their own repos find this SDK as a sibling folder, so no paths need setting:

```
AnyFolder\
  StarRupture-Plugin-SDK\      (git clone --recursive)
  StarRupture-Plugin-<Name>\
```

To use another location, pass `/p:PluginSDKInclude=<path to include>` and `/p:GameSDKRoot=<path to StarRupture SDK>` to MSBuild; they override the defaults. Details are in [PluginDevelopment.md](PluginDevelopment.md#where-the-sdks-live).

See [PluginDevelopment.md](PluginDevelopment.md) for the complete API reference, hook list, config system, pattern scanner, and ImGui integration.

## Build configurations

| Configuration | Target | Defines |
|---|---|---|
| `Client Debug` / `Client Release` | Game client | `MODLOADER_CLIENT_BUILD` |
| `Server Debug` / `Server Release` | Dedicated server | `MODLOADER_SERVER_BUILD` |
| `Debug` / `Release` | Generic (no SDK-specific APIs) | — |

Client builds have access to Input, UI panel, and HUD hooks. These interfaces are `nullptr` on server builds, so guard any client-only code with `#if defined(MODLOADER_CLIENT_BUILD)`.

Network channel (`hooks->Network`) is available on both client and server builds; it is `nullptr` on generic builds. Use `plugin_network_helpers.h` for typed packet send/receive rather than calling `IPluginNetworkChannel` directly.

## Runtime DLL

`dwmapi.dll` is the modloader itself. It is **not** built from this repo. Pre-built binaries are attached to each [release](../../releases/latest).

Do **not** fork or build the main modloader repo just to develop a plugin — this SDK repo is the intended starting point.

## Plugin structure (v19+)

`PluginInit` now receives a single `IPluginSelf*` instead of four separate pointers:

```cpp
extern "C" __declspec(dllexport) bool PluginInit(IPluginSelf* self)
{
    g_self = self; // store — pointer is stable for the plugin's lifetime

    self->logger->Info(self, "Hello from %s", self->name);
    self->config->InitializeFromSchema(self, &MY_SCHEMA);
    self->hooks->Engine->RegisterOnInit(OnEngineInit);
    return true;
}
```

`IPluginSelf` bundles everything your plugin needs:

| Field | Type | Description |
|---|---|---|
| `name` | `const char*` | Plugin name from `PluginInfo` |
| `version` | `const char*` | Plugin version from `PluginInfo` |
| `logger` | `IPluginLogger*` | Logging interface |
| `config` | `IPluginConfig*` | Config read/write interface |
| `hooks` | `IPluginHooks*` | All hook and event sub-interfaces. `nullptr` during `OnPluginLoadHooks` |

There is no `scanner` member. Pattern scanning lives in the optional `OnPluginLoadHooks` export,
which receives its own `IPluginHookScanner` and is the only place a plugin can scan -- see
[PluginDevelopment.md](PluginDevelopment.md#pattern-scanning----onpluginloadhooks--ipluginhookscanner).

The `ExamplePlugin/` files demonstrate the full pattern.

## Keeping a UObject across ticks

A raw `UObject*` held past the tick that fetched it can dangle: the object may be garbage collected and its memory handed to a new object, and a write through the old pointer corrupts whatever lives there now. `include/object_ref.h` is a header-only `ObjectRef<T>` for this. It records the object's `GObjects` slot and class next to the pointer, and `Get()` returns the pointer only while the slot still holds that object, of that class, not marked destroyed or garbage. (If a new object of the same class later takes the same address and slot, `Get()` returns it: it is live and safe to use, but it is not the one you recorded.) It needs no loader support, so it works with any loader version.

```cpp
#include <object_ref.h>

ObjectRef<SDK::UAudioComponent> m_audio;   // member, kept across ticks

m_audio.Set(component);                    // component must be live right now
if (SDK::UAudioComponent* c = m_audio.Get())   // nullptr once it is gone or its slot reused
    c->Stop();
```

`Reset()` clears it, and references are small, trivially copyable, and compare with `==`. Call `Get()` on the game thread (the `Tick` callback, not a render callback), since that is the thread that frees objects. It includes `Basic.hpp` and `CoreUObject_classes.hpp` from the game SDK. The tests in `Tests/ObjectRefTests/` build without the game, against stand-ins for those headers.

## Saved presets

`include/plugin_presets.h` gives a plugin a "Saved Presets" row: a dropdown of the player's saved presets with Save, Rename and Delete. It is header-only and uses only `IModLoaderImGui`. Presets are kept in `<plugin dir>\config\<Plugin>-Presets.ini`, in groups, so one file can serve several panels.

1. Keep one `PluginPresets::Store` for the plugin and load it once, with the path of the file. Pass a logger if you want the store's messages in your log.
2. For each group, keep a `PluginPresets::RowState` and call `RenderSavedRow` from your panel.
3. Give it four small callables: read the live values, apply a loaded preset, say whether a name is one of your own built-in presets, and suggest a name for a new copy.

```cpp
#include <plugin_presets.h>

static PluginPresets::Store s_presets([](const char* line) { MyLog(line); });
static PluginPresets::RowState s_speedRow;

// once, at startup
s_presets.LoadFile(presetsPath);

// in the panel
PluginPresets::Field fields[2];
PluginPresets::RenderSavedRow(ui, s_presets, "speed", "Speed", fields, 2,
    [](PluginPresets::Field* out) { out[0] = { "speed", ReadSpeed() }; out[1] = { "boost", ReadBoost() }; },
    [](const PluginPresets::Field* f, int n) { ApplySpeed(f[0].value, f[1].value); },
    [](const char* name) { return IsBuiltInSpeedName(name); },
    [](char* out, int cap) { snprintf(out, cap, "Custom"); },
    s_speedRow);
```

Save over a selected saved preset asks "You're saving over ... Continue?" first; it replaces the values the live settings supply and keeps any stored key they do not. Save with nothing selected adds a new entry ("Custom", "Custom 2", ...). The dropdown's "(none)" item clears the selection, and `RowState::ClearSelection()` does the same from code: call it when your own built-in preset buttons or hotkeys apply a built-in, so the row stops showing the old selection (and the next Save adds a new entry unless the values now equal a saved preset). When nothing is selected and the live values equal a saved preset (after a restart, say), the row selects the first such preset, so Save over it works at once; picking "(none)" turns this off until a preset is applied. Built-in presets are never written to the file. The store is thread-safe, so a hotkey can read a preset with `Store::Get` while the panel is open.

Players' files are protected: loading never writes, the first rewrite keeps a `.bak` copy beside the file, and a file with a line the store cannot read, or one that exists but could not be read at load (locked, for example), is left alone for the session (the row says so instead of saving). The tests are in `Tests/PluginPresetsTests/` and build without the game. To also check a real presets file, pass its path as the first argument; the file is only read.

## Waypoint: point the player at something

`include/plugin_waypoint.h` shows a small window with a label, an X button, an arrow that turns with the camera and the distance to a target (`250m`, or `1.2km` past a kilometre). It closes itself when the player is within 10 m of the target, or when the target has been gone for 120 ticks (about 2 seconds at 60 fps). It is header-only and needs no loader support and no version-map rows of its own. It draws with `IModLoaderImGui` and reads the player and camera through Game-SDK calls, so set up the SDK globals first, as `MultiVersionGuide.md` says.

1. Keep one `PluginWaypoint::Waypoint` for the plugin (a static or a member).
2. Call `Tick(world)` from your engine tick. This is the only call that reads the game, so it must run on the game thread.
3. Register a widget whose callback calls `Render(ui)`. When `Render` returns false there is nothing to show, so hide the widget. Do the same when `Active()` turns false in your tick.
4. To start, show the widget and call `Set` with a function that finds the target (below), or `SetActor` with an `ObjectRef<SDK::AActor>` built on the game thread. `Set` and `SetActor` are safe from a button click.
5. Call `Clear()` to stop.

```cpp
#include <plugin_waypoint.h>

static PluginWaypoint::Waypoint s_waypoint;

// Called on the game thread every tick while the waypoint is active. Look the
// target up again each time; do not keep a UObject* between calls.
static bool FindHome(void* /*user*/, SDK::UWorld* world, PluginWaypoint::Resolved& out)
{
    SDK::FVector pos;
    if (!MyLookUpHome(world, &pos))     // your own lookup
        return false;                   // gone this tick
    out.x = pos.X; out.y = pos.Y; out.z = pos.Z;
    out.label = MyHomeName();           // optional; leave empty to keep the label given to Set
    return true;
}

// engine tick:      s_waypoint.Tick(world);
// widget callback:  if (!s_waypoint.Render(ui)) { /* hide the widget */ }
// button click:     s_waypoint.Set(&FindHome, nullptr, "Home"); /* show the widget */
```

The arrow follows the camera's yaw, and the distance and the close check are measured from the camera's view target (the character on foot; the drone or vehicle while you are in it). The arrow size and colour, the 10 m close distance and the grace period before a lost target closes the window are the fields of `PluginWaypoint::Options`, passed to the `Waypoint` constructor. Two waypoints in one window need an `imgui->PushIDInt` around each `Render`, because the X button's id is the same.

A plugin that draws its own marker can use `PluginWaypoint::Math` alone. It takes plain doubles and needs no game types. `RelativeBearingDeg(dx, dy, yawDeg)` gives the angle from where the camera faces to the target: 0 ahead, +90 right, -90 left, +-180 behind. `Distance3dMeters(dx, dy, dz)` turns a world-unit offset (centimetres) into metres. For example, a map that has a world-to-map transform and the target's world x and y:

```cpp
const double dx = targetX - playerX;
const double dy = targetY - playerY;
const double arrow = PluginWaypoint::Math::RelativeBearingDeg(dx, dy, cameraYawDegrees);
// For a map that turns with the player, draw the arrow `arrow` degrees
// clockwise from "up". A map that keeps north at the top needs the target's
// bearing from north instead, not this. If the
// transform's WorldToScreen puts the target outside the map rectangle, draw
// the arrow at the rectangle's edge instead of on the target.
```

The tests for `Math::` are in `Tests/WaypointTests/` and build without the game.

## Item stack sizes

`include/item_stack_limits.h` is a header-only helper to apply and restore item stack sizes. It raises `MaxStack` on the items you give it (never below an item's own vanilla stack, never on items that do not stack, capped at 9999) and puts every value back to vanilla on request. Both members are reflected, so the loader reads their offsets from the running game's own reflection data and a build with no version map row still works; `Resolve` is false when the loader cannot give either member at the compiled size. The "does not stack" value is read by name from the game's enum, and if that lookup misses nothing is raised. It needs plugin interface 73 (`plugin_map.h`, which it includes, calls the v73 `DeclareFeature`) and the Game-SDK's `AuItems_classes.hpp`. Call it from `Tick`: it holds the items as `ObjectRef` and checks each before a write. Usage is in the header's comment; the tests in `Tests/ItemStackLimitsTests/` build without the game.

## Go to Item: a Go button

`include/plugin_go_to_item.h` lets a plugin ask the Go to Item plugin to mark where an item is produced, or to mark a place. It is header-only and your plugin does not link against Go to Item.

- Call it from your engine tick only, never from a UI or draw callback: the ModLoader can reload Go to Item and does not wait for another plugin's call to finish. Store the click and act on it in the tick.
- Show your Go button only while `GoToItem::GetIfOn()` returns a table (null: not installed, not loaded or turned off) and, for an item, `CanTrack` returns `GOTO_OK` or `GOTO_NO_LOCATION_YET`.
- `IsTracked` can return an error code such as `GOTO_OFF`: test for `== 1`, not for non-zero.
- Take the table again for each use, and keep no pointer it gives you past the tick.

The header has the worked example, the version checks for newer calls (`GOTOITEM_HAS`) and the full rules.

### Version 3: the search list

Version 3 lets a plugin show Go to Item's own search list. It adds three calls: `SearchRows` (the rows for a query), `AddTargetPick` and `RemoveTargetPick` (tick and untick one location of a target). `ListTargetSources` now also lists the ticked locations that lie beyond the nearest 16, and `ListSources` (version 1) and the `sourceCount` of `ListTracked` and `ListTargets` count them the same way. A total can then be more than `maxSourcesPerItem`: always clamp your loop to your own capacity. A version 1 caller with capacity 16 that loops over the returned total would read past its array.

1. Check that the running Go to Item has them: `GOTOITEM_HAS(api, RemoveTargetPick)`. Use none of the version 3 calls when it is false.
2. In your tick, call `SearchRows(query, kindMask, rows, sizeof(GoToSearchRow), capacity, &total)`. `kindMask` is an OR of `GOTO_KIND_BIT(kind)`. The first call after a pause returns `GOTO_NOT_READY`; ask again on the next tick. Keep the rows you get.
3. In your window, draw them with `include/plugin_go_to_item_rows.h`: `DrawSearchField` for the text box, `DrawResultRow` for each row, `DrawLocations` for a target's locations. They only draw. A click comes back as an `Action`; store it and apply it in the next tick (`TrackTarget`, `AddTargetPick`, `RemoveTargetPick`, `SelectTargetSource`).

Example (the tick part):

```cpp
if (const GoToItemApi* api = GoToItem::GetIfOn())
{
    if (GOTOITEM_HAS(api, RemoveTargetPick))
    {
        static GoToSearchRow rows[32];
        uint32_t total = 0;
        if (api->SearchRows(query, GOTO_KIND_BIT(GOTO_KIND_ITEM), rows,
                            sizeof(GoToSearchRow), 32, &total) == GOTO_OK)
        {
            const uint32_t shown = total < 32 ? total : 32;   // total can be larger than 32
            // keep rows[0 .. shown) for the window to draw
        }
    }
}
```

The header comments give the exact rules: the row size check, what is written when Go to Item is off or not ready, and how ticked locations are ordered.

## Plugin settings (interface 85)

`IPluginHooks::ConfigAdmin` lets a plugin list, read and change the settings that running plugins declare in their config schema. `IPluginConfig::RegisterOnChanged` and `UnregisterOnChanged` tell a plugin when one of its **own** settings is changed through the ModLoader, by `SetSetting` or on the Config tab. Both work on client and server builds.

To use them and still load on older ModLoaders, set `PLUGIN_OPTIONAL_INTERFACE=85`, add `PLUGIN_EXPORT_HOST_INFO()` to one `.cpp` file and use the accessors (see [A newer member only when the loader has it](#a-newer-member-only-when-the-loader-has-it)). On a ModLoader older than interface 85, `PluginOptConfigAdmin`, `PluginOptConfigOnChanged` and `PluginOptConfigOffChanged` return `nullptr`: turn the feature off, or say that it needs a ModLoader with interface 85 or later. (A plugin that cannot work without them can set `PLUGIN_NEEDS_INTERFACE=85` and use the members directly.)

1. In `PluginInit`, register for changes to your own settings.
2. In your engine tick, use a new value the notice kept.
3. In your engine tick, list the settings. The first call measures, the second fills your buffer.
4. Read a value.
5. Check a new value with `PLUGIN_CONFIG_SET_CHECK_ONLY`, which writes nothing.
6. Set it.
7. In `PluginShutdown`, unregister.

Here a plugin works with the brightness setting of a made-up plugin, LampPost:

```cpp
#include <plugin_interface.h>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>

PLUGIN_EXPORT_HOST_INFO()

static IPluginSelf* s_self = nullptr;
static std::atomic<int> s_newNightBrightness{ -1 };   // -1: nothing new

// Can arrive on the render thread, so only keep the new value and use it in the tick.
static void OnMySettingChanged(const char* section, const char* key, const char* newValue)
{
    if (strcmp(section, "Lamp") == 0 && strcmp(key, "NightBrightness") == 0)
        s_newNightBrightness = atoi(newValue);
}

void StartSettings(IPluginSelf* self)   // call from PluginInit
{
    s_self = self;
    if (auto registerOnChanged = PluginOptConfigOnChanged(self->config))
        registerOnChanged(self, &OnMySettingChanged);
    if (!PluginOptConfigAdmin(self->hooks))
        self->logger->Warn(self, "The lamp controls need a ModLoader with interface 85 or later");
}

void UseMyNewSettings()   // call from your engine tick
{
    const int brightness = s_newNightBrightness.exchange(-1);
    if (brightness >= 0)
    {
        // your own setting changed: use brightness here
    }
}

void DimTheLamp()   // call from your engine tick, when the player asks for it
{
    IPluginConfigAdmin* settings = PluginOptConfigAdmin(s_self->hooks);
    if (!settings)
        return;   // older ModLoader: this feature is off

    // List
    const int length = settings->ListSettings(nullptr, 0);
    if (length < 0)
        return;   // for example PLUGIN_CONFIG_ADMIN_NOT_READY: try on a later tick
    std::string list(length + 1, '\0');
    settings->ListSettings(&list[0], list.size());
    list.resize(strlen(list.c_str()));   // a format row, a kind row, then a row per plugin and per setting

    // Read
    char value[768];
    const int valueLength = settings->GetSetting("LampPost", "Light", "Brightness", value, sizeof(value));
    if (valueLength < 0)
        return;   // not installed, no such setting, ...
    if (valueLength >= static_cast<int>(sizeof(value)))
        return;   // value was cut to fit

    // Check without writing: 0 = it would change, 1 = already that value, negative = refused
    if (settings->SetSetting(s_self, "LampPost", "Light", "Brightness", "40",
                             PLUGIN_CONFIG_SET_CHECK_ONLY) != 0)
        return;

    // Set
    if (settings->SetSetting(s_self, "LampPost", "Light", "Brightness", "40", 0) < 0)
        s_self->logger->Warn(s_self, "Could not change the lamp's brightness");
}

void StopSettings()   // call from PluginShutdown
{
    if (auto unregisterOnChanged = PluginOptConfigOffChanged(s_self->config))
        unregisterOnChanged(s_self, &OnMySettingChanged);
}
```

Rules for the three `ConfigAdmin` calls:

- Call them on the game thread only, from `Tick`, never from a render callback. Elsewhere they return `PLUGIN_CONFIG_ADMIN_WRONG_THREAD`. Until the plugins have started they return `PLUGIN_CONFIG_ADMIN_NOT_READY`, so don't rely on them in `PluginInit`.
- Only running plugins with a config schema, and only the settings in it, can be reached. Plugin, section and key names match without regard to case.
- A secret setting cannot be read: `GetSetting` returns `PLUGIN_CONFIG_ADMIN_REFUSED`, and its default and value in the list are empty. The list flags it `hasvalue` when its value, as the declaring plugin's `ReadString` gives it, is not empty (an ini without the key gives the schema default). A setting is secret if its description is tagged `[secret]`, if its key contains `password`, `apikey`, `secret` or `token`, or if it is a String whose key ends in `key` (case does not matter).
- Keybinds can be listed and read but not set. Hidden entries are not listed and cannot be set.
- A value that is not allowed is refused with `PLUGIN_CONFIG_ADMIN_BAD_VALUE`, never clamped or adjusted: one outside the setting's type, range or choices, one with a control character, one that starts or ends with a space or is wrapped in quotes, and one the plugin's ini cannot hold.
- A String value can be at most 767 bytes.
- A number is never stored with a different value from the one you gave. A yes/no setting accepts `true`, `false`, `yes`, `no`, `1` or `0` and is stored as `1` or `0`. A choice is matched without regard to case and stored as the schema writes it.
- `SetSetting` returns 0 when it changed the value and 1 when it already was that value (an integer or float is compared as the number the declaring plugin's `ReadInt` or `ReadFloat` gives, and stored text that is no number never matches; anything else is compared as text). For a secret it never returns 1: any value it accepts returns 0, and a real set writes it and tells of it as a change, so the answer does not show what is stored. A check-only call answers the same way, but cannot tell you that writing the file will fail.
- The first argument of `SetSetting` is your plugin's own `self`, as `PluginInit` received it. The ModLoader only reads its name, to say in its log who made a change or a refused call. `nullptr` is accepted and logged as `?`. The pointer is not checked: pass your own `self` or `nullptr`.
- `SetSetting` cannot be called from inside a change notice, not even check-only: on the game thread it returns `PLUGIN_CONFIG_ADMIN_BUSY`. Note what you need and do it in a later tick.
- The list is tab-separated text, and a backslash, tab, CR or LF inside a field is written as `\\`, `\t`, `\r` or `\n`. Split on real line feeds and tabs first, then unescape each field. The comment above `IPluginConfigAdmin` in `plugin_interface.h` describes every field and return code.

About change notices:

- You hear about your own settings only. A plugin's own `Write*` calls tell nobody, and neither does a `SetSetting` that is check-only, refused or leaves the value as it is. A real `SetSetting` of a secret always counts as a change.
- The notice runs on the thread that made the change: the render thread for the Config tab, the caller's game thread for `SetSetting`. It can run while your plugin's own code runs on another thread, `PluginShutdown` included. Its text pointers are valid only during the call. Use `newValue` for the new value rather than reading the setting back.
- Registering and unregistering are safe from any thread and from inside a notice. Registering the same callback again adds nothing.
- `UnregisterOnChanged` does not wait: a call already under way on another thread can still be running, or about to run, when it returns, so free nothing the callback uses on the strength of it. One can also start while `PluginShutdown` runs, so keep what the callback uses in static state that `PluginShutdown` never frees, such as an atomic. The ModLoader keeps your plugin's DLL loaded while a notice is running, and drops its callbacks when it unloads the plugin.
- It is the same list as `IPluginUIEvents::RegisterOnConfigChanged`, which only a client build has and which older ModLoaders have too.

## Interface versioning

Your plugin declares the interface level it needs. A ModLoader refuses a plugin for its interface level only when that level is higher than the newest one the ModLoader knows, so the lower you can honestly declare, the more ModLoaders load your plugin, even when you build against the newest SDK.

1. Set `PLUGIN_NEEDS_INTERFACE` in your project's preprocessor definitions (every configuration) to the lowest level your plugin uses. Unset, it is 75.
2. Fill `PluginInfo` with `PLUGIN_DECLARED_INTERFACE`, not a number.
3. Raise the level only when the compiler tells you to. An error such as `'Images': is not a member of 'IPluginHooks'` means that member needs a newer ModLoader; the comment on it in `plugin_interface.h` names the level. Members are hidden, and so are `PluginReload`, `PLUGIN_RELOAD_*`, `PluginLoadSetting` and `PluginUnloadSetting` below 73. Other flags and constants are not (`PLUGIN_FIELD_ANY_SIZE` and `PluginCond_*` came in at 74, `PLUGIN_FIELD_LATE` and `PluginWindowFlags_MenuMouseWhereUncovered` at 75), so use one only when your level covers it. An older loader refuses the request or ignores the flag, and that feature stays off.

Use the same value in every file you build into the plugin. Two values in one DLL are a link error (`LNK2038`, `PluginNeedsInterface`).

Example: a plugin that draws library images (`IPluginHooks::Images`, since level 77).

```xml
<PreprocessorDefinitions>PLUGIN_NEEDS_INTERFACE=77;%(PreprocessorDefinitions)</PreprocessorDefinitions>
```

```cpp
static PluginInfo s_pluginInfo = {
    "MyPlugin", "1.0.0", "Your Name", "What this plugin does",
    PLUGIN_DECLARED_INTERFACE, PLUGIN_TARGET_CLIENT,
    PLUGIN_GAME_BUILT_CL, PLUGIN_MAP_MIGRATED
};
```

The plugin is built on the newest SDK but declares 77, so it loads on ModLoader v1.24.0 and later. Without the define the compiler stops at `hooks->Images`. `include/plugin_images.h` does not stop you: a plugin that includes it needs `PLUGIN_NEEDS_INTERFACE=77`, or `PLUGIN_OPTIONAL_INTERFACE=77` as in the next section (the images then draw only on ModLoader v1.28.0 and later), or the images draw nothing. A plugin that touches nothing above 75 needs no define at all and loads on v1.23.0 and later.

| Interface level | First ModLoader that loads it |
|---|---|
| 72 to 75 (75 is the default) | v1.23.0 |
| 76 to 77 (77 is the image library) | v1.24.0 |
| 78 | v1.25.0 |
| 79 | v1.27.0 |
| 80 | v1.28.0 |
| 81 to 85 (85 is [plugin settings](#plugin-settings-interface-85)) | A ModLoader that has that interface level |

### A newer member only when the loader has it

A plugin that needs 73 can still use a member added later, such as `IPluginHooks::Registry` (80), on a loader that has it. Say so with a second define, and the loader says which level it has.

1. Keep `PLUGIN_NEEDS_INTERFACE` at the oldest loader the plugin runs on, and set `PLUGIN_OPTIONAL_INTERFACE` (every configuration, same value in every file) to the newest level it may use. Unset, it is the need.
2. Put `PLUGIN_EXPORT_HOST_INFO()` once in one `.cpp` file of the plugin. It exports `PluginSetHostInfo`, which a loader with interface 80 calls once, after `GetPluginInfo` and before `OnPluginLoadHooks` and `PluginInit`, with its own level. Leave it out and the plugin does not link (`LNK2001`, `PluginSetHostInfo`), so the accessors can never silently stay off.
3. Reach the member through its accessor, not through the raw table, and handle `nullptr`:

```xml
<PreprocessorDefinitions>PLUGIN_NEEDS_INTERFACE=73;PLUGIN_OPTIONAL_INTERFACE=80;%(PreprocessorDefinitions)</PreprocessorDefinitions>
```

```cpp
PLUGIN_EXPORT_HOST_INFO()

void MyTick(const IPluginSelf* self)
{
    if (IPluginRegistry* reg = PluginOptRegistry(self->hooks))
    {
        // the loader is 80 or newer: use *reg
    }
    // otherwise the loader is older: this feature is off, the rest of the plugin works
}
```

The plugin declares 73, so it loads on every loader from 73 up. A loader below 80 never calls the export, so `PluginHostLevel()` stays at 73, every accessor returns `nullptr` and the feature is simply off, even for a member that older loader has (an accessor for level 77 returns `nullptr` on v1.24.0 to v1.27.0). `PluginHostHas(n)` asks whether the loader is known to have level `n`; the level you declared always counts.

| Accessor | Member | Level | Works from |
|---|---|---|---|
| `PluginOptImages(hooks)` | `IPluginHooks::Images` | 77 | ModLoader 1.28.0 |
| `PluginOptDL_AddTexturedTriangles(imgui)` | `IModLoaderImGui::DL_AddTexturedTriangles` | 78 | ModLoader 1.28.0 |
| `PluginOptHostRules(hooks)` | `IPluginHooks::HostRules` | 79 | ModLoader 1.28.0 |
| `PluginOptRegistry(hooks)` | `IPluginHooks::Registry` | 80 | ModLoader 1.28.0 |
| `PluginOptServerAddress(network)` | `IPluginNetworkChannel::GetServerAddress` | 80 | ModLoader 1.28.0 |
| `PluginOptHostRulesState(network)` | `IPluginNetworkChannel::GetHostRulesState` | 81 | A ModLoader with interface 81 |
| `PluginOptHostDenied(network)` | `IPluginNetworkChannel::IsDeniedByHost` | 82 | A ModLoader with interface 82 |
| `PluginOptSendToServerPlugin(network)` | `IPluginNetworkChannel::SendPacketToServerPlugin` | 83 | A ModLoader with interface 83 |
| `PluginOptSendToClientPlugin(network)` | `IPluginNetworkChannel::SendPacketToClientPlugin` | 83 | A ModLoader with interface 83 |
| `PluginOptConfigOnChanged(config)` | `IPluginConfig::RegisterOnChanged` | 85 | A ModLoader with interface 85 |
| `PluginOptConfigOffChanged(config)` | `IPluginConfig::UnregisterOnChanged` | 85 | A ModLoader with interface 85 |
| `PluginOptConfigAdmin(hooks)` | `IPluginHooks::ConfigAdmin` | 85 | A ModLoader with interface 85 |

`PluginImages::Image` (`plugin_images.h`) uses `PluginOptImages` by itself when `PLUGIN_OPTIONAL_INTERFACE` is 77 or higher and the need is below 77.

An accessor exists only when `PLUGIN_OPTIONAL_INTERFACE` is at least its level, so naming one you did not ask for is a compile error. The raw member stays hidden below the need, as in the section above.

The SDK repo is updated alongside each modloader release.
