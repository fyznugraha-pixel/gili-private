#pragma once

#include "ipc/pipe_client.h"

#include <Windows.h>
#include <functional>

namespace gili {

int run_sidecar_exe(HINSTANCE hinst);

int run_sidecar_inproc(
    HINSTANCE hinst,
    bool enable_notch,
    PipeClient::InprocOutgoingCb outgoing_cb,
    std::function<void(PipeClient*)> on_pipe_ready,
    std::function<void()> on_pipe_teardown
);

} // namespace gili
