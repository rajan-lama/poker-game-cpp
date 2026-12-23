#include "WebApi.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <thread>

using namespace poker::web;
using nlohmann::json;

namespace
{
    struct Created
    {
        std::string id;
        std::vector<std::string> tokens;
        std::vector<std::string> names;
    };

    WebApi makeApi(std::size_t maxGames = 200)
    {
        WebApi::Options options;
        options.maxGames = maxGames;
        options.allowClientSeed = true;
        auto counter = std::make_shared<int>(0);
        options.tokenSource = [counter] { return "tok" + std::to_string(++*counter); };
        options.seedSource = [] { return std::uint64_t{99}; };
        return WebApi(std::move(options));
    }

    ApiResponse call(WebApi& api, const std::string& method, const std::string& path, const std::string& token = "",
                     const std::string& body = "", std::map<std::string, std::string> query = {})
    {
        return api.handle(ApiRequest{method, path, token, body, std::move(query)});
    }

    json parse(const ApiResponse& response) { return json::parse(response.body); }

    Created create(WebApi& api, const std::string& body)
    {
        const auto response = call(api, "POST", "/api/games", "", body);
        EXPECT_EQ(response.status, 201) << response.body;
        const json data = parse(response);
        Created out;
        out.id = data["gameId"];
        for (const auto& p : data["players"]) { out.tokens.push_back(p["token"]); out.names.push_back(p["name"]); }
        return out;
    }

    std::string gamePath(const Created& game, const std::string& suffix = "") { return "/api/games/" + game.id + suffix; }

    json state(WebApi& api, const Created& game, std::size_t seat, std::map<std::string, std::string> query = {})
    {
        const auto response = call(api, "GET", gamePath(game), game.tokens[seat], "", std::move(query));
        EXPECT_EQ(response.status, 200) << response.body;
        return parse(response);
    }

    std::string holdemBody(const std::string& extra = "")
    {
        return R"({"variant":"holdem","names":["Ann","Bob","Cy"],"seed":7)" + extra + "}";
    }

    /// Everyone to act checks, or calls when a bet is owed, until the hand is over.
    void playPassively(WebApi& api, const Created& game)
    {
        for (int guard = 0; guard < 200; ++guard)
        {
            const json view = state(api, game, 0);
            if (!view["handInProgress"].get<bool>()) { return; }
            const std::size_t turn = view["currentPlayer"].get<std::size_t>() - 1;
            const json mine = state(api, game, turn);
            if (mine["you"]["maxDiscards"].is_number())
            {
                ASSERT_EQ(call(api, "POST", gamePath(game, "/draw"), game.tokens[turn], R"({"discard":[]})").status, 200);
                continue;
            }
            const bool canCheck = mine["you"]["legalActions"]["canCheck"].get<bool>();
            const auto response =
                call(api, "POST", gamePath(game, "/action"), game.tokens[turn], canCheck ? R"({"type":"check"})" : R"({"type":"call"})");
            ASSERT_EQ(response.status, 200) << response.body;
        }
        FAIL() << "the hand did not end";
    }
}

TEST(WebApiCreateTest, ReturnsAGameIdAndOneTokenPerSeat)
{
    WebApi api = makeApi();
    const auto response = call(api, "POST", "/api/games", "", holdemBody());

    ASSERT_EQ(response.status, 201);
    const json data = parse(response);
    EXPECT_EQ(data["players"].size(), 3U);
    std::set<std::string> tokens;
    for (const auto& p : data["players"]) { tokens.insert(p["token"]); }
    EXPECT_EQ(tokens.size(), 3U);
    EXPECT_FALSE(data.contains("seed")) << "the seed would reveal every card";
}

TEST(WebApiCreateTest, RejectsBadSettingsWithACodeAndTouchesNothing)
{
    WebApi api = makeApi();
    for (const char* body : {"not json", "[1,2]", R"({"names":["A"]})", R"({"names":["A","B"],"variant":"stud"})",
                             R"({"names":["A",""]})", R"({"names":["A",5]})", R"({"names":["A","B"],"chips":-5})",
                             R"({"names":["A","B"],"chips":"lots"})", R"({"names":["A","B"],"structure":"wild"})",
                             R"({"names":["A","B"],"variant":"draw","structure":"nolimit"})",
                             R"({"names":["A","B"],"seed":-1})", R"({"names":["A","B","C","D","E","F","G","H","I","J"]})",
                             R"({"names":["ThisNameIsFarTooLongToBeAcceptedHere","B"]})"})
    {
        const auto response = call(api, "POST", "/api/games", "", body);
        EXPECT_GE(response.status, 400) << body;
        EXPECT_LT(response.status, 500) << body;
        EXPECT_TRUE(parse(response).contains("error")) << body;
    }
}

TEST(WebApiCreateTest, TheServerRefusesGamesBeyondItsLimit)
{
    WebApi api = makeApi(2);
    create(api, holdemBody());
    create(api, holdemBody());

    EXPECT_EQ(call(api, "POST", "/api/games", "", holdemBody()).status, 503);
}

TEST(WebApiCreateTest, EachVariantUsesItsOwnDefaults)
{
    WebApi api = makeApi();
    const auto omaha = create(api, R"({"variant":"omaha","names":["A","B"]})");
    const auto draw = create(api, R"({"variant":"draw","names":["A","B"]})");

    EXPECT_EQ(state(api, omaha, 0)["structure"], "potlimit");
    EXPECT_EQ(state(api, draw, 0)["structure"], "fixedlimit");
    EXPECT_EQ(state(api, draw, 0)["variant"], "draw");
}

TEST(WebApiAuthTest, EveryGameEndpointNeedsAKnownToken)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    const auto other = create(api, holdemBody());

    EXPECT_EQ(call(api, "GET", gamePath(game)).status, 401);
    EXPECT_EQ(call(api, "GET", gamePath(game), "wrong").status, 401);
    EXPECT_EQ(call(api, "GET", gamePath(game), other.tokens[0]).status, 401);   // a token for a different game
    for (const char* action : {"/start", "/action", "/draw"})
    {
        EXPECT_EQ(call(api, "POST", gamePath(game, action), "wrong", "{}").status, 401) << action;
    }
}

TEST(WebApiAuthTest, UnknownRoutesAndMethodsAreRejected)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());

    EXPECT_EQ(call(api, "GET", "/api/games").status, 405);
    EXPECT_EQ(call(api, "GET", "/api/nothing").status, 404);
    EXPECT_EQ(call(api, "GET", "/api/games/missing", "x").status, 404);
    EXPECT_EQ(call(api, "POST", gamePath(game), game.tokens[0]).status, 405);
    EXPECT_EQ(call(api, "GET", gamePath(game, "/action"), game.tokens[0]).status, 405);
    EXPECT_EQ(call(api, "POST", gamePath(game, "/bogus"), game.tokens[0]).status, 404);
}

TEST(WebApiStateTest, ASeatSeesOnlyItsOwnCardsNowAndAtEveryLaterPoint)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);

    std::set<std::string> secrets[3];
    for (std::size_t seat = 0; seat < 3; ++seat)
    {
        const json view = state(api, game, seat);   // a local: looping over a member of a temporary would dangle
        for (const auto& card : view["you"]["cards"]) { secrets[seat].insert(card); }
        ASSERT_EQ(secrets[seat].size(), 2U);
    }
    for (std::size_t seat = 0; seat < 3; ++seat)
    {
        const std::string text = call(api, "GET", gamePath(game), game.tokens[seat]).body;
        for (std::size_t other = 0; other < 3; ++other)
        {
            if (other == seat) { continue; }
            for (const auto& card : secrets[other]) { EXPECT_EQ(text.find("\"" + card + "\""), std::string::npos) << "seat " << seat << " sees " << card; }
        }
    }
}

TEST(WebApiStateTest, HandsAreRevealedOnlyAtShowdownAndNeverAfterAFoldOut)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    const std::size_t first = state(api, game, 0)["currentPlayer"].get<std::size_t>() - 1;
    ASSERT_EQ(call(api, "POST", gamePath(game, "/action"), game.tokens[first], R"({"type":"fold"})").status, 200);
    const std::size_t second = state(api, game, 0)["currentPlayer"].get<std::size_t>() - 1;
    ASSERT_EQ(call(api, "POST", gamePath(game, "/action"), game.tokens[second], R"({"type":"fold"})").status, 200);

    const json view = state(api, game, 0);
    EXPECT_EQ(view["phase"], "completed");
    for (const auto& p : view["players"]) { EXPECT_FALSE(p.contains("revealedCards")); }
    for (const auto& e : view["log"]) { EXPECT_NE(e["type"], "showdown"); }
}

TEST(WebApiStateTest, ALegalActionsBlockIsGivenOnlyToThePlayerWhoseTurnItIs)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);

    const std::size_t turn = state(api, game, 0)["currentPlayer"].get<std::size_t>() - 1;
    for (std::size_t seat = 0; seat < 3; ++seat)
    {
        const json you = state(api, game, seat)["you"];
        EXPECT_EQ(you["isTurn"].get<bool>(), seat == turn);
        EXPECT_EQ(you["legalActions"].is_object(), seat == turn);
    }
}

TEST(WebApiStateTest, SinceReturnsOnlyNewerEventsAndLastSeqAdvances)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    const json all = state(api, game, 0);
    const std::size_t last = all["lastSeq"].get<std::size_t>();
    ASSERT_GT(all["log"].size(), 3U);

    EXPECT_EQ(state(api, game, 0, {{"since", std::to_string(last)}})["log"].size(), 0U);
    const std::size_t turn = all["currentPlayer"].get<std::size_t>() - 1;
    ASSERT_EQ(call(api, "POST", gamePath(game, "/action"), game.tokens[turn], R"({"type":"call"})").status, 200);
    const json newer = state(api, game, 0, {{"since", std::to_string(last)}});

    EXPECT_GE(newer["log"].size(), 2U);   // the call and the next player to act
    for (const auto& e : newer["log"]) { EXPECT_GT(e["seq"].get<std::size_t>(), last); }
    EXPECT_GT(newer["lastSeq"].get<std::size_t>(), last);
    EXPECT_EQ(call(api, "GET", gamePath(game), game.tokens[0], "", {{"since", "abc"}}).status, 400);
}

TEST(WebApiStateTest, ActionResponsesHonourTheSinceCursorToo)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    const auto started = parse(call(api, "POST", gamePath(game, "/start"), game.tokens[0]));
    const std::size_t last = started["lastSeq"].get<std::size_t>();
    ASSERT_GT(started["log"].size(), 3U);
    const std::size_t turn = started["currentPlayer"].get<std::size_t>() - 1;

    const auto response = call(api, "POST", gamePath(game, "/action"), game.tokens[turn], R"({"type":"call"})", {{"since", std::to_string(last)}});

    ASSERT_EQ(response.status, 200);
    const json body = parse(response);   // a local: looping over a member of a temporary would dangle
    for (const auto& e : body["log"]) { EXPECT_GT(e["seq"].get<std::size_t>(), last); }
    EXPECT_EQ(call(api, "POST", gamePath(game, "/action"), game.tokens[turn], R"({"type":"call"})", {{"since", "x"}}).status, 400);
}

TEST(WebApiPlayTest, AWholeHandCanBePlayedAndChipsAreConserved)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);

    playPassively(api, game);

    const json view = state(api, game, 0);
    EXPECT_EQ(view["phase"], "completed");
    std::int64_t total = 0;
    for (const auto& p : view["players"]) { total += p["chips"].get<std::int64_t>(); }
    EXPECT_EQ(total, 3000);
    bool sawShowdown = false;
    for (const auto& e : view["log"]) { sawShowdown = sawShowdown || e["type"] == "showdown"; }
    EXPECT_TRUE(sawShowdown);
    // A new hand can follow, and cannot be started while one is running.
    EXPECT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[1]).status, 200);
    EXPECT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[1]).status, 409);
}

TEST(WebApiPlayTest, RejectedActionsReturnACodeAndChangeNothing)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    const json before = state(api, game, 0);
    const std::size_t turn = before["currentPlayer"].get<std::size_t>() - 1;
    const std::size_t other = (turn + 1) % 3;
    const auto act = [&](std::size_t seat, const std::string& body) {
        return call(api, "POST", gamePath(game, "/action"), game.tokens[seat], body);
    };

    EXPECT_EQ(parse(act(other, R"({"type":"call"})"))["error"]["code"], "notPlayersTurn");
    EXPECT_EQ(parse(act(turn, R"({"type":"check"})"))["error"]["code"], "cannotCheck");
    EXPECT_EQ(parse(act(turn, R"({"type":"raise","amount":11})"))["error"]["code"], "belowMinimum");
    EXPECT_EQ(act(turn, R"({"type":"raise","amount":1.5})").status, 400);
    EXPECT_EQ(act(turn, R"({"type":"raise"})").status, 400);
    EXPECT_EQ(act(turn, R"({"type":"raise","amount":"50"})").status, 400);
    EXPECT_EQ(act(turn, R"({"type":"fly"})").status, 400);
    EXPECT_EQ(act(turn, "{broken").status, 400);

    const json after = state(api, game, 0);
    EXPECT_EQ(after["pot"], before["pot"]);
    EXPECT_EQ(after["currentPlayer"], before["currentPlayer"]);
    EXPECT_EQ(after["lastSeq"], before["lastSeq"]);
}

TEST(WebApiPlayTest, ARaiseUsesTheTotalLevelAndShowsUpInTheLog)
{
    WebApi api = makeApi();
    const auto game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    const std::size_t turn = state(api, game, 0)["currentPlayer"].get<std::size_t>() - 1;

    const auto response = call(api, "POST", gamePath(game, "/action"), game.tokens[turn], R"({"type":"raise","amount":40})");

    ASSERT_EQ(response.status, 200) << response.body;
    const json view = parse(response);
    EXPECT_EQ(view["currentBet"], 40);
    bool logged = false;
    for (const auto& e : view["log"])
    {
        if (e["type"] == "playerActed") { logged = e["action"]["type"] == "raise" && e["action"]["amount"] == 40; }
    }
    EXPECT_TRUE(logged);
}

TEST(WebApiDrawTest, ADrawGameIsPlayableThroughTheApi)
{
    WebApi api = makeApi();
    const auto game = create(api, R"({"variant":"draw","names":["Ann","Bob","Cy"],"seed":5})");
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    for (int i = 0; i < 3; ++i)
    {
        const std::size_t turn = state(api, game, 0)["currentPlayer"].get<std::size_t>() - 1;
        ASSERT_EQ(call(api, "POST", gamePath(game, "/action"), game.tokens[turn], R"({"type":"check"})").status, 200);
    }

    const json drawView = state(api, game, 0);
    ASSERT_EQ(drawView["phase"], "draw");
    const std::size_t drawer = drawView["currentPlayer"].get<std::size_t>() - 1;
    const json mine = state(api, game, drawer);
    EXPECT_EQ(mine["you"]["maxDiscards"], 3);
    EXPECT_TRUE(mine["you"]["legalActions"].is_null());
    const std::string old0 = mine["you"]["cards"][0];

    const auto bad = call(api, "POST", gamePath(game, "/draw"), game.tokens[drawer], R"({"discard":[0,1,2,3]})");
    EXPECT_EQ(parse(bad)["error"]["code"], "tooManyDiscards");
    for (const char* body : {R"({"discard":[7]})", R"({"discard":["Ah"]})", R"({"discard":[-1]})", R"({})"})
    {
        EXPECT_EQ(call(api, "POST", gamePath(game, "/draw"), game.tokens[drawer], body).status, 400) << body;
    }
    EXPECT_EQ(parse(call(api, "POST", gamePath(game, "/draw"), game.tokens[drawer], R"({"discard":[0,0]})"))["error"]["code"], "duplicateDiscard");
    EXPECT_EQ(parse(call(api, "POST", gamePath(game, "/draw"), game.tokens[(drawer + 1) % 3], R"({"discard":[]})"))["error"]["code"], "notPlayersTurn");

    const auto ok = call(api, "POST", gamePath(game, "/draw"), game.tokens[drawer], R"({"discard":[0]})");
    ASSERT_EQ(ok.status, 200) << ok.body;
    const json after = parse(ok);
    EXPECT_NE(after["you"]["cards"][4], old0);   // the replacement joins the hand
    bool privateReceived = false;
    for (const auto& e : after["log"]) { privateReceived = privateReceived || e["type"] == "drawCardsReceived"; }
    EXPECT_TRUE(privateReceived);
    // Another seat sees how many cards were drawn but never the new cards.
    const json watcher = state(api, game, (drawer + 1) % 3);
    for (const auto& e : watcher["log"]) { EXPECT_NE(e["type"], "drawCardsReceived"); }

    playPassively(api, game);
    EXPECT_EQ(state(api, game, 0)["phase"], "completed");
}

TEST(WebApiSessionTest, ASessionEndsWhenOnePlayerHasAllTheChips)
{
    WebApi api = makeApi();
    const auto game = create(api, R"({"names":["Ann","Bob"],"chips":20,"seed":3})");
    bool over = false;
    for (int hand = 0; hand < 100 && !over; ++hand)
    {
        ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
        for (int guard = 0; guard < 50 && state(api, game, 0)["handInProgress"].get<bool>(); ++guard)
        {
            const std::size_t turn = state(api, game, 0)["currentPlayer"].get<std::size_t>() - 1;
            ASSERT_EQ(call(api, "POST", gamePath(game, "/action"), game.tokens[turn], R"({"type":"allIn"})").status, 200);
        }
        over = state(api, game, 0)["sessionOver"].get<bool>();
    }
    ASSERT_TRUE(over);
    EXPECT_EQ(parse(call(api, "POST", gamePath(game, "/start"), game.tokens[0]))["error"]["code"], "sessionOver");
}

TEST(WebApiWaitTest, AHeldRequestIsAnsweredAsSoonAsSomethingHappens)
{
    WebApi api = makeApi();
    const Created game = create(api, holdemBody());

    const auto begun = std::chrono::steady_clock::now();
    json seen;
    std::thread waiter([&] { seen = state(api, game, 1, {{"since", "0"}, {"wait", "20"}}); });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    waiter.join();

    EXPECT_LT(std::chrono::steady_clock::now() - begun, std::chrono::seconds(10));
    EXPECT_EQ(seen["hand"], 1);
    EXPECT_GT(seen["lastSeq"].get<std::size_t>(), 0U);
}

TEST(WebApiWaitTest, AnswersAtOnceWhenThereIsAlreadyNews)
{
    WebApi api = makeApi();
    const Created game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);

    const auto begun = std::chrono::steady_clock::now();
    EXPECT_EQ(state(api, game, 0, {{"since", "0"}, {"wait", "20"}})["hand"], 1);
    EXPECT_LT(std::chrono::steady_clock::now() - begun, std::chrono::seconds(10));
}

TEST(WebApiWaitTest, GivesUpAfterTheWaitWithNothingNew)
{
    WebApi api = makeApi();
    const Created game = create(api, holdemBody());

    const auto begun = std::chrono::steady_clock::now();
    const json view = state(api, game, 0, {{"wait", "1"}});
    EXPECT_GE(std::chrono::steady_clock::now() - begun, std::chrono::milliseconds(900));
    EXPECT_TRUE(view["log"].empty());
}

TEST(WebApiWaitTest, DoesNotHoldRequestsPastTheLimit)
{
    WebApi::Options options;
    options.maxWaiters = 0;
    options.allowClientSeed = true;
    WebApi api(std::move(options));
    const Created game = create(api, holdemBody());

    const auto begun = std::chrono::steady_clock::now();
    state(api, game, 0, {{"wait", "20"}});
    EXPECT_LT(std::chrono::steady_clock::now() - begun, std::chrono::seconds(10));
}

TEST(WebApiWaitTest, RejectsBadWaitsAndUnknownTokensWithoutHolding)
{
    WebApi api = makeApi();
    const Created game = create(api, holdemBody());

    EXPECT_EQ(call(api, "GET", gamePath(game), game.tokens[0], "", {{"wait", "soon"}}).status, 400);
    EXPECT_EQ(call(api, "GET", gamePath(game), "nobody", "", {{"wait", "20"}}).status, 401);
}

TEST(WebApiHistoryTest, ListsFinishedHandsWithOnlyTheSeatsOwnCards)
{
    WebApi api = makeApi();
    const Created game = create(api, holdemBody());
    const auto history = [&](std::size_t seat) {
        const auto response = call(api, "GET", gamePath(game, "/history"), game.tokens[seat]);
        EXPECT_EQ(response.status, 200) << response.body;
        return parse(response)["hands"];
    };

    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    EXPECT_TRUE(history(0).empty()) << "a hand in progress is not history yet";
    playPassively(api, game);
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    playPassively(api, game);

    const json hands = history(1);
    ASSERT_EQ(hands.size(), 2U);
    EXPECT_EQ(hands[0]["hand"], 1);
    EXPECT_EQ(hands[1]["hand"], 2);
    for (const auto& hand : hands)
    {
        EXPECT_EQ(hand["log"].front()["type"], "handStarted");
        EXPECT_EQ(hand["log"].back()["type"], "handCompleted");
        std::size_t deals = 0;
        for (const auto& event : hand["log"])
        {
            if (event["type"] != "privateCardsDealt") { continue; }
            ++deals;
            EXPECT_EQ(event["player"], 2);
        }
        EXPECT_EQ(deals, 1U);
    }
}

TEST(WebApiHistoryTest, NeedsASeatTokenAndGet)
{
    WebApi api = makeApi();
    const Created game = create(api, holdemBody());

    EXPECT_EQ(call(api, "GET", gamePath(game, "/history"), "nobody").status, 401);
    EXPECT_EQ(call(api, "POST", gamePath(game, "/history"), game.tokens[0]).status, 405);
}

namespace
{
    /// A fresh directory per test, removed afterwards.
    struct SaveDir
    {
        std::filesystem::path path;

        SaveDir()
            : path(std::filesystem::temp_directory_path() /
                   ("poker-save-" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name())))
        {
            std::filesystem::remove_all(path);
        }
        ~SaveDir() { std::filesystem::remove_all(path); }

        [[nodiscard]] WebApi open() const
        {
            WebApi::Options options;
            options.saveDir = path;
            options.allowClientSeed = true;
            return WebApi(std::move(options));
        }
    };

    std::vector<json> everySeat(WebApi& api, const Created& game)
    {
        std::vector<json> views;
        for (std::size_t i = 0; i < game.tokens.size(); ++i) { views.push_back(state(api, game, i)); }
        return views;
    }
}

TEST(WebApiSaveTest, ARestartedServerShowsEverySeatTheSameGameAndPlaysOn)
{
    const SaveDir dir;
    Created game;
    std::vector<json> before;
    {
        WebApi api = dir.open();
        game = create(api, holdemBody());
        ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
        playPassively(api, game);
        ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[1]).status, 200);
        before = everySeat(api, game);
    }
    WebApi again = dir.open();
    EXPECT_EQ(again.restoredGames(), 1U);
    EXPECT_EQ(everySeat(again, game), before);
    playPassively(again, game);

    const json finished = state(again, game, 0);
    WebApi third = dir.open();
    EXPECT_EQ(state(third, game, 0), finished) << "moves made after a restart are saved too";
}

TEST(WebApiSaveTest, ADrawExchangeIsRestored)
{
    const SaveDir dir;
    Created game;
    std::vector<json> before;
    {
        WebApi api = dir.open();
        game = create(api, R"({"variant":"draw","names":["Ann","Bob"]})");
        ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
        for (int guard = 0; guard < 10 && state(api, game, 0)["phase"] != "draw"; ++guard)
        {
            const std::size_t turn = state(api, game, 0)["currentPlayer"].get<std::size_t>() - 1;
            const bool canCheck = state(api, game, turn)["you"]["legalActions"]["canCheck"].get<bool>();
            ASSERT_EQ(call(api, "POST", gamePath(game, "/action"), game.tokens[turn],
                           canCheck ? R"({"type":"check"})" : R"({"type":"call"})").status, 200);
        }
        const std::size_t turn = state(api, game, 0)["currentPlayer"].get<std::size_t>() - 1;
        ASSERT_EQ(call(api, "POST", gamePath(game, "/draw"), game.tokens[turn], R"({"discard":[0,2]})").status, 200);
        before = everySeat(api, game);
    }
    WebApi again = dir.open();
    EXPECT_EQ(everySeat(again, game), before);
}

TEST(WebApiSaveTest, ACutOffLastLineIsDroppedAndLaterMovesStillSave)
{
    const SaveDir dir;
    Created game;
    {
        WebApi api = dir.open();
        game = create(api, holdemBody());
    }
    std::ofstream(dir.path / (game.id + ".jsonl"), std::ios::app) << R"({"op":"sta)";
    {
        WebApi api = dir.open();
        ASSERT_EQ(api.restoredGames(), 1U);
        ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
    }
    WebApi api = dir.open();
    EXPECT_EQ(state(api, game, 0)["hand"], 1);
}

TEST(WebApiSaveTest, ADamagedFileIsReportedAndLeftAlone)
{
    const SaveDir dir;
    std::filesystem::create_directories(dir.path);
    const auto file = dir.path / "bad.jsonl";
    std::ofstream(file) << R"({"version":99})" << '\n';

    WebApi api = dir.open();
    EXPECT_EQ(api.restoredGames(), 0U);
    EXPECT_EQ(api.unreadableGames(), std::vector<std::string>{"bad"});
    EXPECT_TRUE(std::filesystem::exists(file));
}

TEST(WebApiSaveTest, SavedFilesAreReadableByTheirOwnerOnly)
{
    namespace fs = std::filesystem;
    const SaveDir dir;
    WebApi api = dir.open();
    const Created game = create(api, holdemBody());
    ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);

    const auto others = fs::perms::group_all | fs::perms::others_all;
    EXPECT_EQ(fs::status(dir.path / (game.id + ".jsonl")).permissions() & others, fs::perms::none);
    EXPECT_EQ(fs::status(dir.path).permissions() & others, fs::perms::none);
}

TEST(WebApiCreateTest, ByDefaultAClientCannotChooseOrLearnTheShuffle)
{
    WebApi api;
    const auto chosen = call(api, "POST", "/api/games", "", holdemBody());
    EXPECT_EQ(chosen.status, 400);
    EXPECT_EQ(parse(chosen)["error"]["code"], "seedNotAllowed");

    const auto created = call(api, "POST", "/api/games", "", R"({"names":["Ann","Bob"]})");
    ASSERT_EQ(created.status, 201) << created.body;
    EXPECT_FALSE(parse(created).contains("seed"));
}

TEST(WebApiBotTest, BotsGetNoTokenAndPlayUntilItIsAHumansTurn)
{
    WebApi api = makeApi();
    const auto response = call(api, "POST", "/api/games", "", R"({"names":["Ann","Bot 1","Bot 2"],"bots":2,"seed":7})");
    ASSERT_EQ(response.status, 201) << response.body;
    const json data = parse(response);
    EXPECT_TRUE(data["players"][0].contains("token"));
    for (std::size_t i = 1; i < 3; ++i)
    {
        EXPECT_FALSE(data["players"][i].contains("token"));
        EXPECT_EQ(data["players"][i]["bot"], true);
    }
    const Created game{data["gameId"], {data["players"][0]["token"]}, {"Ann"}};
    for (int hand = 0; hand < 5 && !state(api, game, 0)["sessionOver"].get<bool>(); ++hand)
    {
        ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
        for (int guard = 0; guard < 50; ++guard)
        {
            const json view = state(api, game, 0);
            if (!view["handInProgress"].get<bool>()) { break; }
            ASSERT_EQ(view["currentPlayer"], 1) << "a bot's turn must never be left waiting";
            ASSERT_EQ(call(api, "POST", gamePath(game, "/action"), game.tokens[0],
                           view["you"]["legalActions"]["canCheck"].get<bool>() ? R"({"type":"check"})" : R"({"type":"call"})")
                          .status,
                      200);
        }
        EXPECT_FALSE(state(api, game, 0)["handInProgress"].get<bool>());
    }
}

TEST(WebApiBotTest, AtLeastOneSeatMustBeHuman)
{
    WebApi api = makeApi();
    for (const char* body : {R"({"names":["A","B"],"bots":2})", R"({"names":["A","B"],"bots":-1})", R"({"names":["A","B"],"bots":"one"})"})
    {
        EXPECT_EQ(call(api, "POST", "/api/games", "", body).status, 400) << body;
    }
}

TEST(WebApiSaveTest, AGameWithBotsIsRestoredMoveForMove)
{
    const SaveDir dir;
    Created game;
    json before;
    {
        WebApi api = dir.open();
        const auto response = call(api, "POST", "/api/games", "", R"({"variant":"draw","names":["Ann","B1","B2"],"bots":2,"seed":4})");
        ASSERT_EQ(response.status, 201) << response.body;
        const json data = parse(response);
        game = Created{data["gameId"], {data["players"][0]["token"]}, {"Ann"}};
        ASSERT_EQ(call(api, "POST", gamePath(game, "/start"), game.tokens[0]).status, 200);
        before = state(api, game, 0);
    }
    WebApi again = dir.open();
    EXPECT_EQ(again.restoredGames(), 1U);
    EXPECT_EQ(state(again, game, 0), before);
}
