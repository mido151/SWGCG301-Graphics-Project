#pragma once
// ---------------------------------------------------------------------------------------------
// gpu-counter.hpp  (Nour - task 83: check for GPU leaks)
//
// Every class that owns an OpenGL object (shader program, texture, sampler, mesh) adds 1 here
// when it creates the object and subtracts 1 when it deletes it. At exit, after all assets are
// cleared, every counter must be 0. A non-zero number means something was never freed.
// ---------------------------------------------------------------------------------------------

#include <cstdio>

namespace our {

    struct GPUCounter {
        inline static int programs = 0;
        inline static int textures = 0;
        inline static int samplers = 0;
        inline static int meshes   = 0;

        static int total() { return programs + textures + samplers + meshes; }

        // Prints how many GPU objects are alive right now.
        static void print() {
            std::printf("[gpu] live objects -> programs: %d, textures: %d, samplers: %d, meshes: %d\n",
                        programs, textures, samplers, meshes);
        }

        // Call at exit, after clearAllAssets(). Returns true if nothing is leaked.
        static bool report() {
            print();
            if (total() == 0) {
                std::printf("[gpu] OK: every GPU object was freed.\n");
                return true;
            }
            std::printf("[gpu] LEAK: some GPU objects were not freed.\n");
            return false;
        }
    };
}