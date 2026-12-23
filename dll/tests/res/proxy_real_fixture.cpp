// proxy_forward_test's stand-in for the System32 DLL a proxy forwards to. Its exports are proxyfx_real.asm's, under the
// names of the proxy's own .def.
#include "proxyfx.h"

extern "C" __declspec(dllexport) FxRealCall g_fxReal = {};
