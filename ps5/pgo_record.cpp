// The recording build only (PGO=record, see tools/pgo.sh). A title has no clean exit, so a
// thread of its own writes the execution counts every 30 seconds to data/dirt2.profraw.
// Built without instrumentation.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <pthread.h>
#include <unistd.h>

#include "recomp/host.h"

// clang's profile runtime (libclang_rt.profile). The instrumented objects refer to
// __llvm_profile_runtime, which would otherwise pull in the part that writes at exit.
extern "C" {
int __llvm_profile_runtime = 0;
uint64_t __llvm_profile_get_size_for_buffer(void);
int __llvm_profile_write_buffer(char* buffer);
void dirt2_ps5_profile_thread(const char* name);

// The runtime's version reads the program's ELF header for an optional build ID. The title has
// no header in memory (address 0 holds code), so there is none (linked with --wrap).
int __wrap___llvm_write_binary_ids(void*) { return 0; }
}

namespace {

bool write_profile(size_t& size) {
    size = __llvm_profile_get_size_for_buffer();
    char* buffer = static_cast<char*>(std::malloc(size));
    if (!buffer) return false;
    bool ok = __llvm_profile_write_buffer(buffer) == 0;
    if (ok) {
        // Whole files only: closing the title mid-write keeps the previous one.
        FILE* f = std::fopen("/app0/data/dirt2.profraw.tmp", "wb");
        ok = f && std::fwrite(buffer, 1, size, f) == size;
        if (f) ok = std::fclose(f) == 0 && ok;
        ok = ok && std::rename("/app0/data/dirt2.profraw.tmp", "/app0/data/dirt2.profraw") == 0;
    }
    std::free(buffer);
    return ok;
}

void* writer(void*) {
    dirt2_ps5_profile_thread("pgo-writer");  // off the frame thread's cores
    rt::log("pgo: recording build; counts go to data/dirt2.profraw every 30 s");
    for (unsigned n = 1;; ++n) {
        sleep(30);
        size_t size = 0;
        const bool ok = write_profile(size);
        rt::log("pgo: write %u %s (%zu KiB)", n, ok ? "done" : "FAILED", size / 1024);
    }
    return nullptr;
}

}  // namespace

// From the first frame (platform/ps5/ps5_perf.cpp).
extern "C" void dirt2_pgo_start() {
    pthread_t thread;
    if (pthread_create(&thread, nullptr, writer, nullptr) == 0) pthread_detach(thread);
    else rt::log("pgo: could not start the writer thread");
}
