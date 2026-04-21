#include "process/worker_process.h"

void worker_process::process() {
    base_process::process();
    if (shared.load_shutdown()) {
        return;
    }

    return;
}
