#pragma once
#include <string>

// Every DaemonShell plugin (.so) exports a function with this signature
extern "C" {
    // Returns true if the module handled the request and populated `out_body`
    using ModuleHandler = bool (*)(const std::string& path, std::string& out_body, std::string& out_content_type);
}
