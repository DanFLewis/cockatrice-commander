// Linked into every test executable on Windows (see cockatrice_add_test). The static object's
// constructor runs before main(), so abort(), failed CRT assertions and Qt's qFatal report to
// stderr and exit instead of blocking a test run behind a modal MSVC dialog.
//
// It must be compiled into each executable as a source file, not linked from a static library:
// the linker drops an archive member whose symbols nothing references, and with it the
// initializer.
#ifdef _WIN32

#include <crtdbg.h>
#include <cstdlib>
#include <windows.h>

namespace
{
struct NoCrashDialogs
{
    NoCrashDialogs()
    {
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#ifdef _DEBUG
        _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
        _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
        _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
        _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
        _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
        _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
#endif
    }
};

NoCrashDialogs noCrashDialogs;
} // namespace

#endif
