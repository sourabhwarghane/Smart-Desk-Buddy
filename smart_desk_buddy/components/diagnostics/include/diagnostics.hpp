#pragma once

#include <cstdint>

namespace sdb {

class Diagnostics {
public:
    static void log_hardware_info();
    static void log_memory_status();
};

}  // namespace sdb