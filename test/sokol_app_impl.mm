// The sokol_app implementation translation unit. Its Metal backend is written in
// Objective-C++, so SOKOL_APP_IMPL must be expanded in an .mm file ; the rest of the
// playground (manual_app.c) stays plain C.
//
// SOKOL_NO_ENTRY : sokol_app.h does not define main(), manual_app.c provides it and
// calls sapp_run() (the default entry would call sokol_main() undeclared, a C++ error)

#define SOKOL_APP_IMPL
#define SOKOL_METAL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
