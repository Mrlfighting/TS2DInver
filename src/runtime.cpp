#include "runtime.h"
#include <windows.h>

// 将 Windows 进程的内核时间和用户时间相加并换算为秒。多线程累计 CPU 时间可超过实际等待时间。
double f90::cpu_time() {
    FILETIME created,exited,kernel,user;
    if(!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))
        throw std::runtime_error("GetProcessTimes failed");
    auto ticks=[](FILETIME x) {return (uint64_t(x.dwHighDateTime)<<32)+x.dwLowDateTime;};
    return (ticks(kernel)+ticks(user))*1e-7;
}
