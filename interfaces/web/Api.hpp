#pragma once

#include <map>
#include <string>

#include <nlohmann/json.hpp>

namespace poker::web
{
    struct ApiRequest
    {
        std::string method;                          ///< "GET" or "POST".
        std::string path;                            ///< For example "/api/games/ab12/action".
        std::string token;                           ///< The seat token (header X-Player-Token); may be empty.
        std::string body;                            ///< JSON text; may be empty.
        std::map<std::string, std::string> query;    ///< Decoded query parameters.
        std::string session = {};                    ///< The login token (header X-Session-Token); may be empty.
    };

    struct ApiResponse
    {
        int status = 200;
        std::string body;   ///< Always JSON.
    };

    inline ApiResponse reply(int status, const nlohmann::json& body) { return ApiResponse{status, body.dump()}; }

    inline ApiResponse failure(int status, const std::string& code, const std::string& message)
    {
        return reply(status, nlohmann::json{{"error", {{"code", code}, {"message", message}}}});
    }
}
