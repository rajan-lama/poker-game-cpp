#include "AccountService.hpp"

#include <sodium.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <stdexcept>

namespace poker::web
{
    using nlohmann::json;

    namespace
    {
        constexpr std::size_t MIN_PASSWORD = 8;
        constexpr std::size_t MAX_PASSWORD = 128;
        constexpr std::size_t MAX_TRACKED_NAMES = 10'000;

        std::string hashPassword(const std::string& password)
        {
            std::array<char, crypto_pwhash_STRBYTES> out{};
            if (crypto_pwhash_str(out.data(), password.data(), password.size(), crypto_pwhash_OPSLIMIT_INTERACTIVE,
                                  crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0)
            {
                throw std::runtime_error("out of memory while hashing a password");
            }
            return out.data();
        }

        bool passwordMatches(const std::string& hash, const std::string& password)
        {
            return crypto_pwhash_str_verify(hash.c_str(), password.data(), password.size()) == 0;
        }

        std::string toHex(const unsigned char* bytes, std::size_t size)
        {
            std::string out(size * 2 + 1, '\0');
            sodium_bin2hex(out.data(), out.size(), bytes, size);
            out.pop_back();
            return out;
        }

        std::string hashSession(const std::string& session)
        {
            std::array<unsigned char, crypto_generichash_BYTES> digest{};
            crypto_generichash(digest.data(), digest.size(), reinterpret_cast<const unsigned char*>(session.data()),
                               session.size(), nullptr, 0);
            return toHex(digest.data(), digest.size());
        }

        bool validName(const std::string& name)
        {
            return name.size() >= 3 && name.size() <= 24 && std::all_of(name.begin(), name.end(), [](unsigned char c) {
                       return std::isalnum(c) != 0 || c == '_' || c == '-';
                   });
        }

        std::string lower(std::string text)
        {
            for (char& c : text) { c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
            return text;
        }
    }

    AccountService::AccountService(IUserStore& store) : store_(store)
    {
        if (sodium_init() < 0) { throw std::runtime_error("libsodium could not start"); }
        decoyHash_ = hashPassword("no account has this password");
    }

    ApiResponse AccountService::handle(const ApiRequest& request)
    {
        try
        {
            const bool post = request.method == "POST";
            if (request.path == "/api/auth/register" && post) { return enter(request, true); }
            if (request.path == "/api/auth/login" && post) { return enter(request, false); }
            if (request.path == "/api/auth/logout" && post)
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                store_.removeSession(hashSession(request.session));
                return reply(200, json::object());
            }
            if ((request.path == "/api/me" || request.path == "/api/me/stats") && request.method == "GET")
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                const auto user = store_.userForSession(hashSession(request.session));
                if (!user) { return failure(401, "loginRequired", "Log in first."); }
                if (request.path == "/api/me") { return reply(200, json{{"username", user->name}}); }
                const UserStats stats = store_.statsOf(user->id);
                json recent = json::array();
                for (const auto& hand : stats.recent)
                {
                    recent.push_back({{"variant", hand.variant}, {"hand", hand.hand}, {"net", hand.net}, {"playedAt", hand.playedAt}});
                }
                return reply(200, json{{"hands", stats.hands}, {"handsWon", stats.handsWon}, {"net", stats.net}, {"recent", recent}});
            }
            return failure(404, "notFound", "No such endpoint.");
        }
        catch (const std::exception&)
        {
            return failure(503, "accountsUnavailable", "Accounts are not available right now.");
        }
    }

    ApiResponse AccountService::enter(const ApiRequest& request, bool registering)
    {
        const json body = json::parse(request.body, nullptr, false);
        if (!body.is_object() || !body.contains("username") || !body["username"].is_string() || !body.contains("password") ||
            !body["password"].is_string())
        {
            return failure(400, "invalidJson", "username and password are needed.");
        }
        const auto name = body["username"].get<std::string>();
        const auto password = body["password"].get<std::string>();

        if (registering)
        {
            if (!validName(name)) { return failure(400, "invalidUsername", "Use 3 to 24 letters, digits, _ or -."); }
            if (password.size() < MIN_PASSWORD || password.size() > MAX_PASSWORD)
            {
                return failure(400, "invalidPassword", "The password must be 8 to 128 characters.");
            }
            std::string hash;
            {
                const std::lock_guard<std::mutex> one(hashing_);
                hash = hashPassword(password);
            }
            const std::lock_guard<std::mutex> lock(mutex_);
            const auto id = store_.createUser(name, hash);
            if (!id) { return failure(409, "usernameTaken", "That name is taken."); }
            return startSession(*id, name, 201);
        }

        if (!validName(name) || password.size() > MAX_PASSWORD) { return failure(401, "badCredentials", "Wrong name or password."); }
        std::optional<StoredUser> user;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            const auto found = failures_.find(lower(name));
            if (found != failures_.end() && found->second.count >= MAX_FAILURES)
            {
                if (std::chrono::steady_clock::now() - found->second.last < LOCK_TIME)
                {
                    return failure(429, "tooManyAttempts", "Too many wrong passwords. Wait a minute.");
                }
                failures_.erase(found);
            }
            user = store_.findUser(name);
        }
        bool matches = false;
        {
            const std::lock_guard<std::mutex> one(hashing_);
            matches = passwordMatches(user ? user->passwordHash : decoyHash_, password) && user.has_value();
        }

        const std::lock_guard<std::mutex> lock(mutex_);
        if (!matches)
        {
            if (failures_.size() >= MAX_TRACKED_NAMES) { failures_.clear(); }
            Failures& entry = failures_[lower(name)];
            ++entry.count;
            entry.last = std::chrono::steady_clock::now();
            return failure(401, "badCredentials", "Wrong name or password.");
        }
        failures_.erase(lower(name));
        return startSession(user->id, user->name, 200);
    }

    ApiResponse AccountService::startSession(UserId user, const std::string& name, int status)
    {
        std::array<unsigned char, 32> bytes{};
        randombytes_buf(bytes.data(), bytes.size());
        const std::string session = toHex(bytes.data(), bytes.size());
        store_.addSession(hashSession(session), user);
        return reply(status, json{{"session", session}, {"username", name}});
    }

    std::optional<UserId> AccountService::userForSession(const std::string& session)
    {
        if (session.empty()) { return std::nullopt; }
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto user = store_.userForSession(hashSession(session));
        if (!user) { return std::nullopt; }
        return user->id;
    }

    void AccountService::claimSeat(const std::string& gameId, std::uint32_t seat, UserId user)
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        store_.claimSeat(gameId, seat, user);
    }

    std::map<std::uint32_t, UserId> AccountService::seatsOf(const std::string& gameId)
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        return store_.seatsOf(gameId);
    }

    void AccountService::recordHand(UserId user, const HandRecord& record)
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        store_.recordHand(user, record);
    }
}
