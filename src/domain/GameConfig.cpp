#include "poker/domain/GameConfig.hpp"

namespace poker::domain
{
    namespace
    {
        using R = common::Result<void, ConfigError>;

        bool usesBlinds(GameVariant variant)
        {
            return variant == GameVariant::TexasHoldem || variant == GameVariant::Omaha;
        }

        bool supportsStructure(GameVariant variant, BettingStructure structure)
        {
            // DECISIONS.md D-03: Hold'em and Omaha accept any structure;
            // Five-Card Draw supports Fixed-Limit only.
            return variant != GameVariant::FiveCardDraw || structure == BettingStructure::FixedLimit;
        }
    }

    GameConfig GameConfig::defaultsFor(GameVariant variant)
    {
        GameConfig config;
        config.variant = variant;
        switch (variant)
        {
        case GameVariant::TexasHoldem:
            config.bettingStructure = BettingStructure::NoLimit;
            break;
        case GameVariant::Omaha:
            config.bettingStructure = BettingStructure::PotLimit;
            break;
        case GameVariant::FiveCardDraw:
            config.bettingStructure = BettingStructure::FixedLimit;
            config.ante = ChipAmount(5);   // Draw has no blinds; the ante builds the pot (D-23)
            break;
        }
        return config;
    }

    common::Result<void, ConfigError> GameConfig::validate() const
    {
        if (minPlayers < MIN_PLAYERS || maxPlayers > MAX_PLAYERS || minPlayers > maxPlayers)
        {
            return R::failure(ConfigError::InvalidPlayerLimits);
        }
        if (startingChips.isZero())
        {
            return R::failure(ConfigError::InvalidStartingChips);
        }
        if (!supportsStructure(variant, bettingStructure))
        {
            return R::failure(ConfigError::UnsupportedBettingStructure);
        }
        if (usesBlinds(variant) && (smallBlind.isZero() || bigBlind < smallBlind))
        {
            return R::failure(ConfigError::InvalidBlinds);
        }
        if (bettingStructure == BettingStructure::FixedLimit &&
            (fixedLimit.smallBet.isZero() || fixedLimit.bigBet < fixedLimit.smallBet ||
             fixedLimit.maxBetsPerRound == 0))
        {
            return R::failure(ConfigError::InvalidFixedLimit);
        }
        if (variant == GameVariant::FiveCardDraw && maxDrawCards > MAX_DRAW_CARDS)
        {
            return R::failure(ConfigError::InvalidDrawLimit);
        }
        return R::success();
    }
}
