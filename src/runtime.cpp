#include "runtime.h"
#include <windows.h>

double f90::cpu_time() {
    FILETIME created,exited,kernel,user;
    if(!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))
        throw std::runtime_error("GetProcessTimes failed");
    auto ticks=[](FILETIME x) {return (uint64_t(x.dwHighDateTime)<<32)+x.dwLowDateTime;};
    return (ticks(kernel)+ticks(user))*1e-7;
}
