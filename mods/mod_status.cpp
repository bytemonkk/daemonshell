#include "../include/module.h"

extern "C" bool handle_request(const std::string& path, std::string& out_body, std::string& out_content_type) {
    if (path == "/status") {
        out_content_type = "application/json";
        out_body = R"({"server":"DaemonShell/0.1","module":"mod_status.so","status":"active"})" "\n";
        return true;
    }
    return false;
}
