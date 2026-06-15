#pragma once
#include "config.h"
#include "account.h"
#include <string>
#include <memory>

enum class RiskDecision { ALLOW, DENY };

class RiskManager {
public:
    RiskManager(const RiskConfig& cfg, std::shared_ptr<Account> account);

    // Check if a new buy is allowed
    RiskDecision check_buy(const std::string& symbol,
                           double              quantity,
                           double              price,
                           std::string&        reason);

    // Check if a sell is allowed
    RiskDecision check_sell(const std::string& symbol,
                            double              quantity,
                            std::string&        reason);

    // Should we cut a position due to stop-loss?
    bool should_stop_loss(const std::string& symbol,
                          double entry_price,
                          double current_price) const;

    // Should we take profit?
    bool should_take_profit(const std::string& symbol,
                            double entry_price,
                            double current_price) const;

    // Check if daily loss limit is breached; halt trading if so
    bool daily_limit_breached() const;

    double max_position_value() const {
        return account_->equity() * cfg_.max_position_pct;
    }

private:
    RiskConfig                cfg_;
    std::shared_ptr<Account>  account_;
};
