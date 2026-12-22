#include "poker/rules/CommunityCardRules.hpp"
#include "poker/rules/FiveCardDrawRules.hpp"

namespace poker::rules
{
    using engine::GamePhase;

    CommunityCardRules CommunityCardRules::texasHoldem() noexcept
    {
        return CommunityCardRules(domain::GameVariant::TexasHoldem, 2, std::nullopt);
    }

    CommunityCardRules CommunityCardRules::omaha() noexcept
    {
        return CommunityCardRules(domain::GameVariant::Omaha, 4, std::size_t{2});
    }

    std::optional<StreetPlan> CommunityCardRules::planAfter(GamePhase bettingPhase) const noexcept
    {
        switch (bettingPhase)
        {
        case GamePhase::PreFlop: return StreetPlan{StreetStep::DealCommunityCards, 3};   // the flop
        case GamePhase::Flop:    return StreetPlan{StreetStep::DealCommunityCards, 1};   // the turn
        case GamePhase::Turn:    return StreetPlan{StreetStep::DealCommunityCards, 1};   // the river
        case GamePhase::River:   return StreetPlan{StreetStep::Showdown, 0};
        default:                 return std::nullopt;
        }
    }

    domain::ChipAmount CommunityCardRules::fixedBetSize(GamePhase bettingPhase,
                                                        const domain::FixedLimitConfig& limits) const noexcept
    {
        const bool late = bettingPhase == GamePhase::Turn || bettingPhase == GamePhase::River;
        return late ? limits.bigBet : limits.smallBet;
    }

    std::optional<StreetPlan> FiveCardDrawRules::planAfter(GamePhase bettingPhase) const noexcept
    {
        switch (bettingPhase)
        {
        case GamePhase::FirstBettingRound:  return StreetPlan{StreetStep::Draw, 0};
        case GamePhase::SecondBettingRound: return StreetPlan{StreetStep::Showdown, 0};
        default:                            return std::nullopt;
        }
    }

    domain::ChipAmount FiveCardDrawRules::fixedBetSize(GamePhase bettingPhase,
                                                       const domain::FixedLimitConfig& limits) const noexcept
    {
        return bettingPhase == GamePhase::SecondBettingRound ? limits.bigBet : limits.smallBet;
    }

    std::unique_ptr<const IGameRules> makeRules(domain::GameVariant variant)
    {
        switch (variant)
        {
        case domain::GameVariant::TexasHoldem:  return std::make_unique<CommunityCardRules>(CommunityCardRules::texasHoldem());
        case domain::GameVariant::Omaha:        return std::make_unique<CommunityCardRules>(CommunityCardRules::omaha());
        case domain::GameVariant::FiveCardDraw: return std::make_unique<FiveCardDrawRules>();
        }
        return nullptr;
    }
}
