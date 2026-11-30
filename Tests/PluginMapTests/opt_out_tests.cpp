// A client build against a Game-SDK without the runtime overrides. It passes
// by compiling: PLUGIN_ALLOW_DUMPED_ADDRESSES is what lets it. STATIC_CLASS_IMPL
// stands for the Game-SDK's macro, which plugin_map.h takes as its sign.
#define STUB_WITHOUT_OVERRIDES
#define STATIC_CLASS_IMPL(Name)
#define PLUGIN_ALLOW_DUMPED_ADDRESSES

#include <Basic.hpp>
#include <plugin_interface.h>
#include <plugin_map.h>

#ifdef SDK_RUNTIME_OVERRIDES
#error "this file must build without the runtime overrides"
#endif
