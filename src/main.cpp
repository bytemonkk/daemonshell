#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <dlfcn.h>
#include "../include/module.h"

struct Config {
    int port = 9090;
    std::string message = "DAEMONSHELL: Rooted in darkness. Built to serve.";
    std::string module_path = "/home/jarvis/daemonshell/mods/mod_status.so";
};

Config load_config(const std::string& path) {
    Config cfg;
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[daemonshell] Warning: could not open " << path
                  << ", using defaults.\n";
        return cfg;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;

        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);

        if (key == "port") cfg.port = std::stoi(value);
        else if (key == "message") cfg.message = value;
        else if (key == "module") cfg.module_path = value;
    }
    return cfg;
}

std::string parse_path(const std::string& raw_request) {
    std::istringstream iss(raw_request);
    std::string method, path;
    iss >> method >> path;
    return path.empty() ? "/" : path;
}

int main() {
    Config cfg = load_config("/etc/daemonshell/daemonshell.conf");

    // Load the .so plugin dynamically at runtime
    ModuleHandler plugin_handler = nullptr;
    void* handle = dlopen(cfg.module_path.c_str(), RTLD_LAZY);
    if (handle) {
        plugin_handler = reinterpret_cast<ModuleHandler>(dlsym(handle, "handle_request"));
        if (plugin_handler) {
            std::cout << "[daemonshell] Loaded plugin: " << cfg.module_path << std::endl;
        } else {
            std::cerr << "[daemonshell] dlsym error: " << dlerror() << std::endl;
        }
    } else {
        std::cerr << "[daemonshell] No plugin loaded: " << dlerror() << std::endl;
    }

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket failed");
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(cfg.port);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("bind failed");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 10) < 0) {
        perror("listen failed");
        close(server_fd);
        return 1;
    }

    std::cout << "[daemonshell] Listening on http://127.0.0.1:" << cfg.port << std::endl;

    while (true) {
        int client_fd = accept(server_fd, nullptr, nullptr);
        if (client_fd < 0) {
            perror("accept failed");
            continue;
        }

        char buffer[4096] = {0};
        ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);
        if (bytes_read < 0) {
            perror("read failed");
            close(client_fd);
            continue;
        }

        std::string req_path = parse_path(std::string(buffer, bytes_read));
        std::string body = cfg.message + "\n";
        std::string content_type = "text/plain";

        // Let the plugin handle the request if it wants to
        if (plugin_handler) {
            plugin_handler(req_path, body, content_type);
        }

        std::string response =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: " + content_type + "\r\n"
            "Server: DaemonShell/0.1\r\n"
            "Content-Length: " + std::to_string(body.size()) + "\r\n"
            "Connection: close\r\n"
            "\r\n" + body;

        send(client_fd, response.c_str(), response.size(), 0);
        close(client_fd);
    }

    if (handle) dlclose(handle);
    close(server_fd);
    return 0;
}
