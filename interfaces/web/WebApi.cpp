#include "WebApi.hpp"

#include "poker/application/BotPlayer.hpp"
#include "poker/common/SeededRandomProvider.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <iostream>
#include <random>
#include <variant>

namespace poker::web
{
    using nlohmann::json;
    using namespace poker::engine;

    namespace
    {
        constexpr std::size_t MAX_NAME_LENGTH = 24;
        constexpr std::size_t MAX_WAIT_SECONDS = 25;
        constexpr int JOURNAL_VERSION = 1;

        template <class... Ts>
        struct Overloaded : Ts...
        {
            using Ts::operator()...;
        };
        template <class... Ts>
        Overloaded(Ts...) -> Overloaded<Ts...>;

        /// Sets a flag for one scope, so an early return cannot leave it set.
        struct Replaying
        {
            explicit Replaying(bool& value) : flag(value) { flag = true; }
            ~Replaying() { flag = false; }
            bool& flag;
        };

        std::string randomHex(std::size_t bytes)
        {
            static thread_local std::random_device device;
            std::string out;
            static constexpr char DIGITS[] = "0123456789abcdef";
            for (std::size_t i = 0; i < bytes; ++i)
            {
                const unsigned value = device() & 0xFFU;
                out.push_back(DIGITS[value >> 4]);
                out.push_back(DIGITS[value & 0xFU]);
            }
            return out;
        }

        json cardsJson(const std::vector<domain::Card>& cards)
        {
            json out = json::array();
            for (const auto& card : cards) { out.push_back(card.toString()); }
            return out;
        }

        std::string handStatusName(domain::HandStatus status)
        {
            switch (status)
            {
            case domain::HandStatus::Active: return "active";
            case domain::HandStatus::Folded: return "folded";
            case domain::HandStatus::AllIn:  return "allIn";
            }
            return "unknown";
        }

        std::string seatStatusName(domain::SeatStatus status)
        {
            switch (status)
            {
            case domain::SeatStatus::Seated:     return "seated";
            case domain::SeatStatus::Eliminated: return "eliminated";
            case domain::SeatStatus::SittingOut: return "sittingOut";
            }
            return "unknown";
        }

        std::string phaseCode(GamePhase phase)
        {
            switch (phase)
            {
            case GamePhase::Waiting:            return "waiting";
            case GamePhase::Starting:           return "starting";
            case GamePhase::Dealing:            return "dealing";
            case GamePhase::PreFlop:            return "preFlop";
            case GamePhase::Flop:               return "flop";
            case GamePhase::Turn:               return "turn";
            case GamePhase::River:              return "river";
            case GamePhase::FirstBettingRound:  return "firstBettingRound";
            case GamePhase::Draw:               return "draw";
            case GamePhase::SecondBettingRound: return "secondBettingRound";
            case GamePhase::Showdown:           return "showdown";
            case GamePhase::Settlement:         return "settlement";
            case GamePhase::Completed:          return "completed";
            }
            return "unknown";
        }

        std::string variantName(domain::GameVariant variant)
        {
            switch (variant)
            {
            case domain::GameVariant::TexasHoldem:  return "holdem";
            case domain::GameVariant::Omaha:        return "omaha";
            case domain::GameVariant::FiveCardDraw: return "draw";
            }
            return "unknown";
        }

        std::string structureName(domain::BettingStructure structure)
        {
            switch (structure)
            {
            case domain::BettingStructure::NoLimit:    return "nolimit";
            case domain::BettingStructure::PotLimit:   return "potlimit";
            case domain::BettingStructure::FixedLimit: return "fixedlimit";
            }
            return "unknown";
        }

        std::string actionErrorCode(ActionError error)
        {
            switch (error)
            {
            case ActionError::NoActiveRound:      return "noActiveRound";
            case ActionError::UnknownPlayer:      return "unknownPlayer";
            case ActionError::InvalidSeat:        return "invalidSeat";
            case ActionError::PlayerCannotAct:    return "playerCannotAct";
            case ActionError::NotPlayersTurn:     return "notPlayersTurn";
            case ActionError::CannotCheck:        return "cannotCheck";
            case ActionError::NothingToCall:      return "nothingToCall";
            case ActionError::BetNotAllowed:      return "betNotAllowed";
            case ActionError::NothingToRaise:     return "nothingToRaise";
            case ActionError::InvalidAmount:      return "invalidAmount";
            case ActionError::InsufficientChips:  return "insufficientChips";
            case ActionError::BelowMinimum:       return "belowMinimum";
            case ActionError::AboveMaximum:       return "aboveMaximum";
            case ActionError::BettingNotReopened: return "bettingNotReopened";
            case ActionError::RaiseCapReached:    return "raiseCapReached";
            }
            return "invalidAction";
        }

        std::string drawErrorCode(DrawError error)
        {
            switch (error)
            {
            case DrawError::NoDrawInProgress: return "noDrawInProgress";
            case DrawError::UnknownPlayer:    return "unknownPlayer";
            case DrawError::NotPlayersTurn:   return "notPlayersTurn";
            case DrawError::TooManyDiscards:  return "tooManyDiscards";
            case DrawError::CardNotInHand:    return "cardNotInHand";
            case DrawError::DuplicateDiscard: return "duplicateDiscard";
            }
            return "invalidDraw";
        }

        json actionJson(const ActionKind& action)
        {
            return std::visit(
                Overloaded{[](const Fold&) { return json{{"type", "fold"}}; },
                           [](const Check&) { return json{{"type", "check"}}; },
                           [](const Call&) { return json{{"type", "call"}}; },
                           [](const Bet& a) { return json{{"type", "bet"}, {"amount", a.amount.value()}}; },
                           [](const Raise& a) { return json{{"type", "raise"}, {"amount", a.raiseTo.value()}}; },
                           [](const AllIn&) { return json{{"type", "allIn"}}; }},
                action);
        }

        json legalJson(const LegalActions& legal)
        {
            return json{{"canFold", legal.canFold},
                        {"canCheck", legal.canCheck},
                        {"canCall", legal.canCall},
                        {"callAmount", legal.callAmount.value()},
                        {"canBet", legal.canBet},
                        {"minBet", legal.minBet.value()},
                        {"maxBet", legal.maxBet.value()},
                        {"canRaise", legal.canRaise},
                        {"minRaiseTo", legal.minRaiseTo.value()},
                        {"maxRaiseTo", legal.maxRaiseTo.value()},
                        {"canAllIn", legal.canAllIn},
                        {"allInTotal", legal.allInTotal.value()}};
        }

        json eventJson(const EventData& data)
        {
            return std::visit(
                Overloaded{
                    [](const HandStarted& e) {
                        return json{{"type", "handStarted"}, {"hand", e.handNumber}, {"dealer", e.dealer.value()},
                                    {"smallBlind", e.smallBlind.value()}, {"bigBlind", e.bigBlind.value()}};
                    },
                    [](const PrivateCardsDealt& e) {
                        return json{{"type", "privateCardsDealt"}, {"player", e.player.value()}, {"cards", cardsJson(e.cards)}};
                    },
                    [](const ForcedBetPosted& e) {
                        const char* kind = e.kind == ForcedBetKind::Ante ? "ante"
                                           : e.kind == ForcedBetKind::SmallBlind ? "smallBlind" : "bigBlind";
                        return json{{"type", "forcedBet"}, {"player", e.player.value()}, {"kind", kind},
                                    {"amount", e.amount.value()}};
                    },
                    [](const PhaseChanged& e) {
                        return json{{"type", "phaseChanged"}, {"from", phaseCode(e.from)}, {"to", phaseCode(e.to)}};
                    },
                    [](const CommunityCardsRevealed& e) {
                        return json{{"type", "communityCards"}, {"cards", cardsJson(e.cards)}};
                    },
                    [](const PlayerToAct& e) { return json{{"type", "playerToAct"}, {"player", e.player.value()}}; },
                    [](const PlayerActed& e) {
                        return json{{"type", "playerActed"}, {"player", e.player.value()}, {"action", actionJson(e.action)},
                                    {"committed", e.committed.value()}, {"allIn", e.allIn}};
                    },
                    [](const ShowdownStarted& e) {
                        json hands = json::array();
                        for (const auto& hand : e.hands)
                        {
                            hands.push_back({{"player", hand.player.value()}, {"cards", cardsJson(hand.cards)},
                                             {"handName", hand.handName}});
                        }
                        return json{{"type", "showdown"}, {"hands", hands}};
                    },
                    [](const HandEndedWithoutShowdown& e) {
                        return json{{"type", "wonWithoutShowdown"}, {"player", e.winner.value()}};
                    },
                    [](const UncalledBetReturned& e) {
                        return json{{"type", "uncalledBetReturned"}, {"player", e.player.value()}, {"amount", e.amount.value()}};
                    },
                    [](const PotAwarded& e) {
                        return json{{"type", "potAwarded"}, {"pot", e.potIndex}, {"player", e.player.value()},
                                    {"amount", e.amount.value()}};
                    },
                    [](const PlayerEliminated& e) { return json{{"type", "eliminated"}, {"player", e.player.value()}}; },
                    [](const HandCompleted& e) { return json{{"type", "handCompleted"}, {"hand", e.handNumber}}; },
                    [](const PlayerDrew& e) {
                        return json{{"type", "playerDrew"}, {"player", e.player.value()}, {"count", e.count}};
                    },
                    [](const DrawCardsReceived& e) {
                        return json{{"type", "drawCardsReceived"}, {"player", e.player.value()}, {"cards", cardsJson(e.cards)}};
                    }},
                data);
        }

        /// A JSON number that is a whole, positive integer within a sane range.
        std::optional<std::int64_t> positiveInteger(const json& value)
        {
            if (!value.is_number_integer()) { return std::nullopt; }
            const auto n = value.get<std::int64_t>();
            if (n <= 0 || n > 1'000'000'000'000LL) { return std::nullopt; }
            return n;
        }

        std::optional<json> parseBody(const std::string& body)
        {
            if (body.empty()) { return json::object(); }
            json parsed = json::parse(body, nullptr, false);
            if (parsed.is_discarded() || !parsed.is_object()) { return std::nullopt; }
            return parsed;
        }

        /// An optional whole-number query parameter; 0 when absent, empty on bad input.
        std::optional<std::size_t> numberOf(const ApiRequest& request, const char* name)
        {
            std::size_t number = 0;
            const auto it = request.query.find(name);
            if (it == request.query.end()) { return number; }
            const auto& text = it->second;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
            if (error != std::errc{} || end != text.data() + text.size()) { return std::nullopt; }
            return number;
        }

        /// "/api/games/abc/action" -> {"abc", "action"}.
        struct Route
        {
            bool valid = false;
            std::string id;
            std::string action;
        };

        Route routeOf(const std::string& path)
        {
            const std::string prefix = "/api/games/";
            if (path.rfind(prefix, 0) != 0) { return {}; }
            const std::string rest = path.substr(prefix.size());
            const auto slash = rest.find('/');
            Route route;
            route.valid = true;
            route.id = rest.substr(0, slash);
            if (slash != std::string::npos) { route.action = rest.substr(slash + 1); }
            if (route.id.empty()) { route.valid = false; }
            return route;
        }
    }

    WebApi::WebApi() : WebApi(Options{}) {}

    WebApi::WebApi(Options options) : options_(std::move(options))
    {
        if (!options_.seedSource)
        {
            options_.seedSource = [] {
                static thread_local std::random_device device;
                return (static_cast<std::uint64_t>(device()) << 32U) | device();
            };
        }
        if (!options_.tokenSource) { options_.tokenSource = [] { return randomHex(16); }; }
        if (options_.saveDir)
        {
            journal_.emplace(*options_.saveDir);
            restoreAll();
        }
    }

    ApiResponse WebApi::handle(const ApiRequest& request)
    {
        // Accounts are consulted before the game lock: they have their own, and logging in is slow on purpose.
        IAccounts* const accounts = options_.accounts;
        if (request.path == "/api/config" && request.method == "GET")
        {
            return reply(200, json{{"accounts", accounts != nullptr}});
        }
        std::optional<UserId> user;
        if (accounts != nullptr)
        {
            if (request.path.rfind("/api/auth/", 0) == 0 || request.path == "/api/me" || request.path.rfind("/api/me/", 0) == 0)
            {
                return accounts->handle(request);
            }
            try { user = accounts->userForSession(request.session); }
            catch (const std::exception&) { return failure(503, "accountsUnavailable", "Accounts are not available right now."); }
            if (!user) { return failure(401, "loginRequired", "Log in first."); }
        }

        std::unique_lock<std::mutex> lock(mutex_);

        if (request.path == "/api/games")
        {
            if (request.method != "POST") { return failure(405, "methodNotAllowed", "Use POST to create a game."); }
            return createGame(request);
        }
        const Route route = routeOf(request.path);
        if (!route.valid) { return failure(404, "notFound", "No such endpoint."); }
        const auto found = games_.find(route.id);
        if (found == games_.end()) { return failure(404, "gameNotFound", "No such game."); }
        Game& game = found->second;
        if (user)
        {
            if (const Seat* seat = authenticate(game, request)) { linkUser(game, *seat, *user); }
        }

        if (route.action.empty())
        {
            if (request.method != "GET") { return failure(405, "methodNotAllowed", "Use GET."); }
            return showGame(game, request, lock);
        }
        if (route.action == "history")
        {
            if (request.method != "GET") { return failure(405, "methodNotAllowed", "Use GET."); }
            return showHistory(game, request);
        }
        if (request.method != "POST") { return failure(405, "methodNotAllowed", "Use POST."); }
        if (route.action == "start") { return startHand(game, request); }
        if (route.action == "action") { return act(game, request); }
        if (route.action == "draw") { return draw(game, request); }
        return failure(404, "notFound", "No such endpoint.");
    }

    const WebApi::Seat* WebApi::authenticate(const Game& game, const ApiRequest& request) const
    {
        if (request.token.empty()) { return nullptr; }
        for (const Seat& seat : game.seats)
        {
            if (seat.token == request.token) { return &seat; }
        }
        return nullptr;
    }

    // ------------------------------------------------------------------ creating a game

    ApiResponse WebApi::createGame(const ApiRequest& request)
    {
        const auto body = parseBody(request.body);
        if (!body) { return failure(400, "invalidJson", "The request body must be a JSON object."); }
        if (games_.size() >= options_.maxGames) { return failure(503, "tooManyGames", "The server is full."); }

        std::uint64_t seed = options_.seedSource();
        if (const auto it = body->find("seed"); it != body->end())
        {
            if (!options_.allowClientSeed) { return failure(400, "seedNotAllowed", "The server chooses the shuffle."); }
            if (!it->is_number_unsigned()) { return failure(400, "invalidSeed", "seed must be a whole number."); }
            seed = it->get<std::uint64_t>();
        }
        ApiResponse error;
        auto game = buildGame(*body, seed, error);
        if (!game) { return error; }

        for (Seat& seat : game->seats) { seat.token = options_.tokenSource(); }
        game->id = options_.tokenSource();
        json players = json::array();
        json saved = json::array();
        for (const Seat& seat : game->seats)
        {
            if (seat.bot) { players.push_back({{"id", seat.id.value()}, {"name", seat.name}, {"bot", true}}); }
            else { players.push_back({{"id", seat.id.value()}, {"name", seat.name}, {"token", seat.token}}); }
            saved.push_back(seat.token);
        }
        if (journal_)
        {
            if (!journal_->create(game->id, {{"version", JOURNAL_VERSION}, {"seed", seed}, {"settings", *body}, {"tokens", saved}}))
            {
                return failure(500, "saveFailed", "The game could not be saved.");
            }
            game->saved = true;
        }
        const std::string id = game->id;
        games_.emplace(id, std::move(*game));
        return reply(201, json{{"gameId", id}, {"players", players}});
    }

    std::optional<WebApi::Game> WebApi::buildGame(const json& settings, std::uint64_t seed, ApiResponse& error) const
    {
        domain::GameVariant variant = domain::GameVariant::TexasHoldem;
        if (const auto it = settings.find("variant"); it != settings.end())
        {
            const std::string v = it->is_string() ? it->get<std::string>() : "";
            if (v == "holdem") { variant = domain::GameVariant::TexasHoldem; }
            else if (v == "omaha") { variant = domain::GameVariant::Omaha; }
            else if (v == "draw") { variant = domain::GameVariant::FiveCardDraw; }
            else { { error = failure(400, "invalidVariant", "variant must be holdem, omaha or draw."); return std::nullopt; } }
        }
        domain::GameConfig config = domain::GameConfig::defaultsFor(variant);

        if (const auto it = settings.find("structure"); it != settings.end())
        {
            const std::string s = it->is_string() ? it->get<std::string>() : "";
            if (s == "nolimit") { config.bettingStructure = domain::BettingStructure::NoLimit; }
            else if (s == "potlimit") { config.bettingStructure = domain::BettingStructure::PotLimit; }
            else if (s == "fixedlimit") { config.bettingStructure = domain::BettingStructure::FixedLimit; }
            else { { error = failure(400, "invalidStructure", "structure must be nolimit, potlimit or fixedlimit."); return std::nullopt; } }
        }
        const auto chipField = [&](const char* key, domain::ChipAmount& target, bool allowZero) -> bool {
            const auto it = settings.find(key);
            if (it == settings.end()) { return true; }
            if (allowZero && it->is_number_integer() && it->get<std::int64_t>() == 0)
            {
                target = domain::ChipAmount(0);
                return true;
            }
            const auto n = positiveInteger(*it);
            if (!n) { return false; }
            target = domain::ChipAmount(*n);
            return true;
        };
        if (!chipField("chips", config.startingChips, false) || !chipField("smallBlind", config.smallBlind, false) ||
            !chipField("bigBlind", config.bigBlind, false) || !chipField("ante", config.ante, true))
        {
            { error = failure(400, "invalidAmount", "chips, blinds and ante must be whole numbers (ante may be 0)."); return std::nullopt; }
        }

        const auto namesIt = settings.find("names");
        if (namesIt == settings.end() || !namesIt->is_array()) { { error = failure(400, "invalidNames", "names must be a list of 2 to 9 names."); return std::nullopt; } }
        std::vector<PlayerRegistration> registrations;
        std::vector<Seat> seats;
        for (const json& entry : *namesIt)
        {
            if (!entry.is_string()) { { error = failure(400, "invalidNames", "Every name must be text."); return std::nullopt; } }
            std::string name = entry.get<std::string>();
            if (name.empty() || name.size() > MAX_NAME_LENGTH)
            {
                { error = failure(400, "invalidNames", "Names must be 1 to 24 characters."); return std::nullopt; }
            }
            const auto id = domain::PlayerId(static_cast<std::uint32_t>(registrations.size() + 1));
            registrations.push_back({id, name});
            seats.push_back({id, std::move(name), options_.tokenSource()});
        }

        if (const auto it = settings.find("bots"); it != settings.end())
        {
            if (!it->is_number_unsigned() || it->get<std::size_t>() >= seats.size())
            {
                error = failure(400, "invalidBots", "bots must be fewer than the number of names: at least one player is human.");
                return std::nullopt;
            }
            for (std::size_t i = seats.size() - it->get<std::size_t>(); i < seats.size(); ++i) { seats[i].bot = true; }
        }
        config.randomSeed = seed;

        auto created = GameEngine::create(config, std::move(registrations), std::make_unique<common::SeededRandomProvider>(seed));
        if (!created)
        {
            error = failure(400, created.error() == EngineError::InvalidPlayerCount ? "invalidNames" : "invalidConfig",
                            "The game settings are not valid for this variant.");
            return std::nullopt;
        }
        return Game{std::move(created).value(), std::move(seats), {}, 1, {}, false};
    }

    // ------------------------------------------------------------------ saving and restoring

    void WebApi::journalMove(Game& game, const Seat& seat, const std::string& op, const std::string& body)
    {
        if (!game.saved) { return; }
        // A finished session has nothing to resume. A file that cannot be extended is removed, because
        // restoring it later would silently take the game back to an earlier point.
        const json move{{"op", op}, {"seat", seat.id.value()}, {"body", body}, {"seq", game.nextSeq}};
        const bool over = game.engine.isSessionOver();
        if (over || !journal_->append(game.id, move))
        {
            if (!over) { std::cerr << "Could not save game " << game.id << "; it will not survive a restart.\n"; }
            journal_->remove(game.id);
            game.saved = false;
        }
    }

    void WebApi::runBots(Game& game)
    {
        if (replaying_) { return; }
        for (;;)
        {
            const auto current = game.engine.currentPlayer();
            if (!current) { return; }
            const auto found = std::find_if(game.seats.begin(), game.seats.end(),
                                            [&](const Seat& s) { return s.id == *current && s.bot; });
            if (found == game.seats.end()) { return; }

            const auto view = game.engine.playerView(found->id).value();
            const auto variant = game.engine.config().variant;
            const auto trained = options_.botPolicies.find(variant);
            const auto move = application::chooseBotMove(
                view, variant, trained == options_.botPolicies.end() ? nullptr : &trained->second);
            std::string op;
            json body;
            GameEngine::Events events;
            if (const auto* draw = std::get_if<application::BotDraw>(&move))
            {
                json positions = json::array();
                for (const auto& card : draw->discards)
                {
                    const auto at = std::find(view.holeCards.begin(), view.holeCards.end(), card);
                    positions.push_back(static_cast<std::size_t>(at - view.holeCards.begin()));
                }
                op = "draw";
                body = {{"discard", positions}};
                auto result = game.engine.processDraw(found->id, draw->discards);
                if (!result) { std::cerr << "A computer player's exchange was refused in game " << game.id << ".\n"; return; }
                events = std::move(result).value();
            }
            else
            {
                const auto& action = std::get<ActionKind>(move);
                op = "action";
                body = actionJson(action);
                auto result = game.engine.processAction({found->id, action});
                if (!result) { std::cerr << "A computer player's action was refused in game " << game.id << ".\n"; return; }
                events = std::move(result).value();
            }
            record(game, events);
            journalMove(game, *found, op, body.dump());
        }
    }

    void WebApi::linkUser(Game& game, const Seat& seat, UserId user)
    {
        // One seat per user and one user per seat: a shared device opening other seats links nothing more.
        if (seat.bot || game.users.contains(seat.id.value())) { return; }
        for (const auto& [id, linked] : game.users)
        {
            if (linked == user) { return; }
        }
        try
        {
            options_.accounts->claimSeat(game.id, seat.id.value(), user);
            game.users = options_.accounts->seatsOf(game.id);
        }
        catch (const std::exception& e) { std::cerr << "Could not link a player in game " << game.id << ": " << e.what() << "\n"; }
    }

    void WebApi::recordResults(Game& game)
    {
        const auto view = game.engine.publicView();
        for (const auto& [seatId, user] : game.users)
        {
            const auto before = game.chipsAtStart.find(seatId);
            if (before == game.chipsAtStart.end()) { continue; }
            const auto player = std::find_if(view.players.begin(), view.players.end(),
                                             [&](const auto& p) { return p.id.value() == seatId; });
            // Players already out of the game were not dealt into this hand.
            if (player == view.players.end() || before->second == 0) { continue; }

            json events = json::array();
            for (const LogEntry& entry : game.log)
            {
                if (entry.data.at("type") == "handStarted") { events = json::array(); }
                if (!entry.recipient || entry.recipient->value() == seatId) { events.push_back(entry.data); }
            }
            const HandRecord result{game.id, view.handNumber, variantName(game.engine.config().variant),
                                    player->chips.value() - before->second, events.dump()};
            try { options_.accounts->recordHand(user, result); }
            catch (const std::exception& e) { std::cerr << "Could not record a hand of game " << game.id << ": " << e.what() << "\n"; }
        }
    }

    void WebApi::restoreAll()
    {
        for (const auto& saved : journal_->load())
        {
            if (games_.size() < options_.maxGames && restore(saved)) { ++restored_; }
            else { unreadable_.push_back(saved.id); }
        }
    }

    bool WebApi::restore(const GameJournal::Saved& saved)
    {
        try
        {
            if (saved.lines.empty()) { return false; }
            const json& header = saved.lines.front();
            if (header.at("version") != JOURNAL_VERSION) { return false; }
            ApiResponse error;
            auto game = buildGame(header.at("settings"), header.at("seed").get<std::uint64_t>(), error);
            if (!game || header.at("tokens").size() != game->seats.size()) { return false; }
            for (std::size_t i = 0; i < game->seats.size(); ++i) { game->seats[i].token = header.at("tokens")[i].get<std::string>(); }
            game->id = saved.id;

            // Replayed with saving off, through the same code as live requests. Bot moves were saved too,
            // so they are replayed as written rather than chosen again.
            const Replaying replaying(replaying_);
            for (std::size_t i = 1; i < saved.lines.size(); ++i)
            {
                const json& move = saved.lines[i];
                const auto id = move.at("seat").get<std::uint32_t>();
                if (id == 0 || id > game->seats.size()) { return false; }
                ApiRequest request;
                request.method = "POST";
                request.token = game->seats[id - 1].token;
                request.body = move.at("body").get<std::string>();
                const auto op = move.at("op").get<std::string>();
                const ApiResponse done = op == "start"  ? startHand(*game, request)
                                         : op == "action" ? act(*game, request)
                                         : op == "draw"   ? draw(*game, request)
                                                          : failure(400, "invalidOp", "Unknown move.");
                // A different event count means the rules no longer play this game the way it was saved.
                if (done.status != 200 || move.at("seq") != game->nextSeq) { return false; }
            }
            // Rewriting drops a cut-off last line, so later moves are not appended after it.
            // If it cannot, the game is not offered: playing on unsaved would leave a stale file to restore later.
            if (!journal_->rewrite(saved.id, saved.lines)) { return false; }
            game->saved = true;
            replaying_ = false;
            if (options_.accounts != nullptr)
            {
                try { game->users = options_.accounts->seatsOf(game->id); }
                catch (const std::exception& e) { std::cerr << "Could not load the players of game " << game->id << ": " << e.what() << "\n"; }
            }
            runBots(*game);
            games_.emplace(saved.id, std::move(*game));
            return true;
        }
        catch (const json::exception&)
        {
            return false;
        }
    }

    // ------------------------------------------------------------------ reading state

    json WebApi::stateFor(const Game& game, const Seat& seat, std::size_t since) const
    {
        const auto personal = game.engine.playerView(seat.id);
        const PublicGameView& view = personal.value().publicView;
        const auto& config = game.engine.config();

        json players = json::array();
        for (const auto& p : view.players)
        {
            json entry{{"id", p.id.value()},
                       {"name", p.name},
                       {"bot", std::any_of(game.seats.begin(), game.seats.end(),
                                           [&](const Seat& s) { return s.id == p.id && s.bot; })},
                       {"chips", p.chips.value()},
                       {"handStatus", handStatusName(p.handStatus)},
                       {"seatStatus", seatStatusName(p.seatStatus)},
                       {"cardCount", p.cardCount},
                       {"isDealer", p.isDealer},
                       {"isSmallBlind", p.isSmallBlind},
                       {"isBigBlind", p.isBigBlind},
                       {"roundBet", p.roundBet.value()},
                       {"handContribution", p.handContribution.value()}};
            if (p.revealedCards) { entry["revealedCards"] = cardsJson(*p.revealedCards); }
            players.push_back(std::move(entry));
        }

        json log = json::array();
        std::size_t last = since;
        for (const LogEntry& entry : game.log)
        {
            if (entry.seq <= since) { continue; }
            last = std::max(last, entry.seq);
            if (entry.recipient && *entry.recipient != seat.id) { continue; }
            json item = entry.data;
            item["seq"] = entry.seq;
            log.push_back(std::move(item));
        }

        json you{{"id", seat.id.value()},
                 {"name", seat.name},
                 {"cards", cardsJson(personal.value().holeCards)},
                 {"isTurn", view.currentPlayer && *view.currentPlayer == seat.id},
                 {"legalActions", personal.value().legalActions ? legalJson(*personal.value().legalActions) : json(nullptr)},
                 {"maxDiscards", personal.value().maxDiscards ? json(*personal.value().maxDiscards) : json(nullptr)}};

        return json{{"variant", variantName(config.variant)},
                    {"structure", structureName(config.bettingStructure)},
                    {"hand", view.handNumber},
                    {"phase", phaseCode(view.phase)},
                    {"board", cardsJson(view.communityCards)},
                    {"pot", view.pot.value()},
                    {"currentBet", view.currentBet.value()},
                    {"currentPlayer", view.currentPlayer ? json(view.currentPlayer->value()) : json(nullptr)},
                    {"handInProgress", view.phase != GamePhase::Waiting && view.phase != GamePhase::Completed},
                    {"sessionOver", game.engine.isSessionOver()},
                    {"players", players},
                    {"you", you},
                    {"log", log},
                    {"lastSeq", last}};
    }

    ApiResponse WebApi::showGame(Game& game, const ApiRequest& request, std::unique_lock<std::mutex>& lock)
    {
        const Seat* seat = authenticate(game, request);
        if (seat == nullptr) { return failure(401, "unauthorized", "Missing or unknown player token."); }
        const auto since = numberOf(request, "since");
        if (!since) { return failure(400, "invalidSince", "since must be a number."); }
        const auto wait = numberOf(request, "wait");
        if (!wait) { return failure(400, "invalidWait", "wait must be a number of seconds."); }
        if (*wait > 0 && waiters_ < options_.maxWaiters)
        {
            // Releases the lock while waiting. Games are never removed, so `game` and `seat` stay valid.
            ++waiters_;
            changed_.wait_for(lock, std::chrono::seconds(std::min(*wait, MAX_WAIT_SECONDS)),
                              [&] { return game.nextSeq - 1 > *since; });
            --waiters_;
        }
        return reply(200, stateFor(game, *seat, *since));
    }

    ApiResponse WebApi::showHistory(const Game& game, const ApiRequest& request) const
    {
        const Seat* seat = authenticate(game, request);
        if (seat == nullptr) { return failure(401, "unauthorized", "Missing or unknown player token."); }

        json hands = json::array();
        json current = json::array();
        for (const LogEntry& entry : game.log)
        {
            if (entry.recipient && *entry.recipient != seat->id) { continue; }
            const std::string type = entry.data.at("type");
            if (type == "handStarted") { current = json::array(); }
            json item = entry.data;
            item["seq"] = entry.seq;
            current.push_back(std::move(item));
            if (type == "handCompleted") { hands.push_back({{"hand", entry.data.at("hand")}, {"log", current}}); }
        }
        return reply(200, json{{"hands", hands}});
    }

    // ------------------------------------------------------------------ changing state

    void WebApi::record(Game& game, const GameEngine::Events& events)
    {
        for (const GameEvent& event : events)
        {
            game.log.push_back({game.nextSeq++, event.recipient, eventJson(event.data)});
        }
        // Hands replayed from a saved game were recorded when they were played.
        const bool finished = std::any_of(events.begin(), events.end(), [](const GameEvent& e) {
            return std::holds_alternative<HandCompleted>(e.data);
        });
        if (finished && !replaying_ && options_.accounts != nullptr) { recordResults(game); }
        changed_.notify_all();   // held requests read the state once the caller releases the lock
    }

    ApiResponse WebApi::startHand(Game& game, const ApiRequest& request)
    {
        const Seat* seat = authenticate(game, request);
        if (seat == nullptr) { return failure(401, "unauthorized", "Missing or unknown player token."); }
        const auto since = numberOf(request, "since");
        if (!since) { return failure(400, "invalidSince", "since must be a number."); }
        std::map<std::uint32_t, std::int64_t> chips;
        for (const auto& p : game.engine.publicView().players) { chips[p.id.value()] = p.chips.value(); }
        auto started = game.engine.startHand();
        if (!started)
        {
            const char* code = started.error() == EngineError::SessionOver ? "sessionOver" : "handInProgress";
            return failure(409, code, "A new hand cannot be dealt now.");
        }
        game.chipsAtStart = std::move(chips);
        record(game, started.value());
        journalMove(game, *seat, "start", request.body);
        runBots(game);
        return reply(200, stateFor(game, *seat, *since));
    }

    ApiResponse WebApi::act(Game& game, const ApiRequest& request)
    {
        const Seat* seat = authenticate(game, request);
        if (seat == nullptr) { return failure(401, "unauthorized", "Missing or unknown player token."); }
        const auto since = numberOf(request, "since");
        if (!since) { return failure(400, "invalidSince", "since must be a number."); }
        const auto body = parseBody(request.body);
        if (!body) { return failure(400, "invalidJson", "The request body must be a JSON object."); }

        const std::string type = body->contains("type") && (*body)["type"].is_string() ? (*body)["type"].get<std::string>() : "";
        ActionKind action;
        if (type == "fold") { action = Fold{}; }
        else if (type == "check") { action = Check{}; }
        else if (type == "call") { action = Call{}; }
        else if (type == "allIn") { action = AllIn{}; }
        else if (type == "bet" || type == "raise")
        {
            const auto amount = body->contains("amount") ? positiveInteger((*body)["amount"]) : std::nullopt;
            if (!amount) { return failure(400, "invalidAmount", "amount must be a whole number above zero."); }
            if (type == "bet") { action = Bet{domain::ChipAmount(*amount)}; }
            else { action = Raise{domain::ChipAmount(*amount)}; }
        }
        else { return failure(400, "invalidType", "type must be fold, check, call, bet, raise or allIn."); }

        auto result = game.engine.processAction({seat->id, action});
        if (!result)
        {
            return failure(409, actionErrorCode(result.error()), "That action is not allowed right now.");
        }
        record(game, result.value());
        journalMove(game, *seat, "action", request.body);
        runBots(game);
        return reply(200, stateFor(game, *seat, *since));
    }

    ApiResponse WebApi::draw(Game& game, const ApiRequest& request)
    {
        const Seat* seat = authenticate(game, request);
        if (seat == nullptr) { return failure(401, "unauthorized", "Missing or unknown player token."); }
        const auto since = numberOf(request, "since");
        if (!since) { return failure(400, "invalidSince", "since must be a number."); }
        const auto body = parseBody(request.body);
        if (!body) { return failure(400, "invalidJson", "The request body must be a JSON object."); }
        const auto it = body->find("discard");
        if (it == body->end() || !it->is_array()) { return failure(400, "invalidDiscard", "discard must be a list of card positions."); }

        // Positions index the seat's own hand, so a client never names cards it does not hold.
        const auto hand = game.engine.playerView(seat->id).value().holeCards;
        std::vector<domain::Card> discards;
        for (const json& position : *it)
        {
            if (!position.is_number_unsigned() || position.get<std::size_t>() >= hand.size())
            {
                return failure(400, "invalidDiscard", "Each position must be a card number in your hand.");
            }
            discards.push_back(hand[position.get<std::size_t>()]);
        }
        auto result = game.engine.processDraw(seat->id, discards);
        if (!result) { return failure(409, drawErrorCode(result.error()), "That exchange is not allowed right now."); }
        record(game, result.value());
        journalMove(game, *seat, "draw", request.body);
        runBots(game);
        return reply(200, stateFor(game, *seat, *since));
    }
}
