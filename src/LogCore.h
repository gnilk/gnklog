//
// Created by gnilk on 19.10.23.
//

#ifndef GNKLOG_LOGCORE_H
#define GNKLOG_LOGCORE_H

#include <chrono>

namespace gnilk {

    // The max name of a logger instance
#ifndef LOG_MAX_NAME_LEN
    #define LOG_MAX_NAME_LEN 64
#endif

#if defined(_WIN32) && defined(_MSC_VER)
    // MSVC has no pid_t; _getpid() (Log.cpp) returns an int. Nothing of <Windows.h> here: a public header that includes
    // it hands its macros (CreateWindow, min/max, ...) to every user of the logger - and inside the namespace it put
    // <process.h>'s declarations in gnilk:: as well
    typedef int pid_t;
#endif
    using LogClock = std::chrono::system_clock;
    using LogTimeStamp = std::chrono::time_point<LogClock>;

    enum LogLevel {
        kNone     = 0,
        kDebug    = 100,
        kInfo     = 200,
        kWarning  = 300,
        kError    = 400,
        kCritical = 500,
        kCustom   = 600,
    };

    enum class IPCMechanism {
        kQueue,     // in-process queue, this is ok if you are not calling fork and so forth (default)
        kFifo,      // in case you have out-of-process stuff sharing logger (fork), you can use this or 'pipe'
        kPipe,      // in case you have out-of-process stuff sharing logger (fork), you can use this or 'fifo'
    };


}

#endif //GNKLOG_LOGCORE_H
