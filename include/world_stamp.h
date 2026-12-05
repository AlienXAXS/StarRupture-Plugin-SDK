#pragma once
#include <Engine_classes.hpp>
#include <object_ref.h>

// Which world a cache was built for.
//
// A world's address can be handed to the next world after travel, and loading
// the same map again gives it the same name too, so neither the pointer nor an
// ObjectRef to the world tells the two apart on its own. Call Advance() from
// your world begin and end play callbacks, keep a WorldStamp next to the cache,
// and drop the cache when Changed() says so.
//
// The generation is one counter per plugin DLL. Header-only, no loader support
// needed. Game thread only.
class WorldStamp
{
public:
    static void Advance() { ++s_generation; }

    // True when `world` is not the one recorded: the generation moved on, the
    // world object differs, there is no world, or nothing was recorded yet.
    // Records `world`.
    bool Changed(SDK::UWorld* world)
    {
        const ObjectRef<SDK::UWorld> now(world);
        const bool changed = !world || m_generation != s_generation || m_world != now;
        m_world      = now;
        m_generation = s_generation;
        return changed;
    }

    void Reset() { *this = WorldStamp(); }

private:
    static inline uint32_t s_generation = 1;

    ObjectRef<SDK::UWorld> m_world;
    uint32_t               m_generation = 0;
};
