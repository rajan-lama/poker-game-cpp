// The web server: the JSON API (WebApi) plus the built React client as static files.
// By default it listens on 127.0.0.1 only (DECISIONS.md D-24).

#include "WebApi.hpp"

#include <httplib.h>

#include <charconv>
#include <filesystem>
#include <iostream>
#include <string>

namespace
{
    constexpr std::size_t MAX_BODY_BYTES = 16 * 1024;
    constexpr std::size_t SERVER_THREADS = 64;   // well above WebApi's held-request limit, so moves always get through

    void usage()
    {
        std::cout << "Usage: poker_web [--host H] [--port N] [--static DIR] [--save-dir DIR]\n"
                     "  --host H     Address to listen on (default 127.0.0.1; use 0.0.0.0 for other devices on your network).\n"
                     "  --port N     Port (default 8080).\n"
                     "  --static DIR The built React client (default: interfaces/gui/dist).\n"
                     "  --save-dir DIR  Keep games in DIR so they survive a restart (off by default).\n";
    }
}

int main(int argc, char** argv)
{
    std::string host = "127.0.0.1";
    int port = 8080;
    std::filesystem::path staticDir = POKER_GUI_DIST_DIR;
    poker::web::WebApi::Options options;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--help") { usage(); return 0; }
        if (i + 1 >= argc) { std::cerr << "Missing value for " << arg << "\n"; usage(); return 2; }
        const std::string value = argv[++i];
        if (arg == "--host") { host = value; }
        else if (arg == "--static") { staticDir = value; }
        else if (arg == "--save-dir") { options.saveDir = value; }
        else if (arg == "--port")
        {
            const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), port);
            if (error != std::errc{} || end != value.data() + value.size() || port < 1 || port > 65535)
            {
                std::cerr << "--port must be 1 to 65535.\n";
                return 2;
            }
        }
        else { std::cerr << "Unknown option " << arg << "\n"; usage(); return 2; }
    }

    const bool saving = options.saveDir.has_value();
    poker::web::WebApi api(std::move(options));
    if (saving)
    {
        std::cout << "Restored " << api.restoredGames() << " saved game(s).\n";
        for (const auto& id : api.unreadableGames()) { std::cerr << "Could not restore saved game " << id << "; its file was left as it is.\n"; }
    }
    httplib::Server server;
    server.set_payload_max_length(MAX_BODY_BYTES);
    server.new_task_queue = [] { return new httplib::ThreadPool(SERVER_THREADS); };

    server.set_file_extension_and_mimetype_mapping("webmanifest", "application/manifest+json");

    const auto handle = [&api](const httplib::Request& request, httplib::Response& response) {
        poker::web::ApiRequest in;
        in.method = request.method;
        in.path = request.path;
        in.token = request.get_header_value("X-Player-Token");
        in.body = request.body;
        for (const auto& [key, value] : request.params) { in.query[key] = value; }
        const poker::web::ApiResponse out = api.handle(in);
        response.status = out.status;
        response.set_header("Cache-Control", "no-store");
        response.set_content(out.body, "application/json");
    };
    server.Get(R"(/api/.*)", handle);
    server.Post(R"(/api/.*)", handle);

    if (std::filesystem::exists(staticDir / "index.html"))
    {
        server.set_mount_point("/", staticDir.string());
        std::cout << "Serving the client from " << staticDir.string() << "\n";
    }
    else
    {
        std::cout << "No built client at " << staticDir.string() << " (run 'npm install && npm run build' in interfaces/gui).\n"
                  << "The API at /api works without it.\n";
    }

    std::cout << "Poker server on http://" << host << ":" << port << "\n";
    if (!server.listen(host, port))
    {
        std::cerr << "Could not listen on " << host << ":" << port << " (is the port in use?).\n";
        return 1;
    }
    return 0;
}
