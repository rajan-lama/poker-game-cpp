#include "poker/engine/PotManager.hpp"

#include "poker/evaluation/HandComparator.hpp"

#include <algorithm>
#include <numeric>
#include <set>
#include <stdexcept>

namespace poker::engine
{
    using domain::ChipAmount;
    using evaluation::HandComparator;
    using evaluation::HandEvaluationResult;

    namespace
    {
        using Chips = std::int64_t;
        template <typename T>
        using Res = common::Result<T, PotError>;
    }

    common::Result<PotBreakdown, PotError> PotManager::calculate(std::span<const ChipAmount> contributions,
                                                                 std::span<const bool> folded)
    {
        using R = Res<PotBreakdown>;
        const std::size_t n = contributions.size();
        if (folded.size() != n) { return R::failure(PotError::SizeMismatch); }

        std::vector<Chips> put(n);
        for (std::size_t i = 0; i < n; ++i) { put[i] = contributions[i].value(); }

        PotBreakdown result;
        const bool anyContender = [&]
        {
            for (std::size_t i = 0; i < n; ++i)
            {
                if (!folded[i]) { return true; }
            }
            return false;
        }();
        const Chips total = std::accumulate(put.begin(), put.end(), Chips{0});
        if (total == 0) { return R::success(result); }
        if (!anyContender) { return R::failure(PotError::NoContenders); }

        // Uncalled bet: what the single highest contributor put in above the second highest.
        std::size_t top = 0;
        for (std::size_t i = 1; i < n; ++i)
        {
            if (put[i] > put[top]) { top = i; }
        }
        Chips second = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            if (i != top) { second = std::max(second, put[i]); }
        }
        if (put[top] > second)
        {
            result.uncalled = UncalledReturn{top, ChipAmount(put[top] - second)};
            put[top] = second;
        }

        // One pot per distinct contribution level among players who can still win.
        std::set<Chips> levels;
        for (std::size_t i = 0; i < n; ++i)
        {
            if (!folded[i] && put[i] > 0) { levels.insert(put[i]); }
        }
        Chips previous = 0;
        for (const Chips level : levels)
        {
            Chips amount = 0;
            for (std::size_t i = 0; i < n; ++i)
            {
                amount += std::min(put[i], level) - std::min(put[i], previous);
            }
            Pot pot{ChipAmount(amount), {}};
            for (std::size_t i = 0; i < n; ++i)
            {
                if (!folded[i] && put[i] >= level) { pot.eligibleSeats.push_back(i); }
            }
            if (amount > 0) { result.pots.push_back(std::move(pot)); }
            previous = level;
        }

        // Chips folded players put in above every remaining player's level (not reachable in
        // normal play, but never lost): they join the last pot.
        Chips above = 0;
        for (std::size_t i = 0; i < n; ++i) { above += std::max<Chips>(0, put[i] - previous); }
        if (above > 0)
        {
            if (result.pots.empty()) { return R::failure(PotError::NoContenders); }
            result.pots.back().amount = ChipAmount(result.pots.back().amount.value() + above);
        }
        return R::success(std::move(result));
    }

    common::Result<Settlement, PotError> PotManager::settle(
        PotBreakdown breakdown, std::span<const std::optional<HandEvaluationResult>> hands, std::size_t dealerSeat)
    {
        using R = Res<Settlement>;
        const std::size_t n = hands.size();
        if (n == 0 || dealerSeat >= n) { return R::failure(PotError::InvalidSeat); }

        Settlement settlement;
        settlement.payouts.assign(n, ChipAmount(0));
        std::vector<Chips> paid(n, 0);

        for (std::size_t p = 0; p < breakdown.pots.size(); ++p)
        {
            const Pot& pot = breakdown.pots[p];
            if (pot.eligibleSeats.empty()) { return R::failure(PotError::NoContenders); }

            std::vector<std::size_t> winners;
            if (pot.eligibleSeats.size() == 1)
            {
                winners = pot.eligibleSeats;   // nobody to compare against
            }
            else
            {
                std::vector<HandEvaluationResult> contenders;
                for (const std::size_t seat : pot.eligibleSeats)
                {
                    if (seat >= n) { return R::failure(PotError::InvalidSeat); }
                    if (!hands[seat]) { return R::failure(PotError::MissingHand); }
                    contenders.push_back(*hands[seat]);
                }
                for (const std::size_t index : HandComparator::determineWinners(contenders))
                {
                    winners.push_back(pot.eligibleSeats[index]);
                }
            }

            // Clockwise from the first seat left of the dealer; the dealer is last.
            std::sort(winners.begin(), winners.end(), [&](std::size_t a, std::size_t b)
                      {
                          const auto distance = [&](std::size_t seat) { return (seat + n - dealerSeat - 1) % n; };
                          return distance(a) < distance(b);
                      });

            const Chips amount = pot.amount.value();
            const Chips share = amount / static_cast<Chips>(winners.size());
            Chips oddChips = amount % static_cast<Chips>(winners.size());
            for (const std::size_t seat : winners)
            {
                Chips won = share;
                if (oddChips > 0)
                {
                    ++won;
                    --oddChips;
                }
                if (won > 0)
                {
                    settlement.awards.push_back(PotAward{p, seat, ChipAmount(won)});
                    paid[seat] += won;
                }
            }
        }

        if (breakdown.uncalled) { paid[breakdown.uncalled->seat] += breakdown.uncalled->amount.value(); }

        Chips potTotal = breakdown.uncalled ? breakdown.uncalled->amount.value() : 0;
        for (const Pot& pot : breakdown.pots) { potTotal += pot.amount.value(); }
        if (std::accumulate(paid.begin(), paid.end(), Chips{0}) != potTotal) { return R::failure(PotError::Imbalance); }

        for (std::size_t i = 0; i < n; ++i) { settlement.payouts[i] = ChipAmount(paid[i]); }
        settlement.breakdown = std::move(breakdown);
        return R::success(std::move(settlement));
    }

    void PotManager::pay(std::vector<domain::Player>& players, std::span<const ChipAmount> payouts)
    {
        if (payouts.size() != players.size()) { throw std::invalid_argument("PotManager::pay: size mismatch"); }
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            if (!payouts[i].isZero()) { players[i].creditChips(payouts[i]); }
        }
    }
}
