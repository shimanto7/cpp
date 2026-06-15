#pragma once
#include "strategy.h"
#include "risk_manager.h"
#include "order_manager.h"
#include "market_data.h"
#include "account.h"
#include <memory>
#include <vector>
#include <string>

struct Decision {
    std::string symbol;
    Signal      action   = Signal::HOLD;
    double      quantity = 0.0;
    double      price    = 0.0;
    std::string reason;
    bool        executed = false;
    std::string order_id;
};

class DecisionEngine {
public:
    DecisionEngine(std::shared_ptr<Strategy>      strategy,
                   std::shared_ptr<RiskManager>   risk,
                   std::shared_ptr<OrderManager>  orders,
                   std::shared_ptr<Account>       account,
                   std::shared_ptr<MarketData>    market);

    // Evaluate all symbols and execute approved signals
    std::vector<Decision> run_cycle(const std::vector<std::string>& symbols);

    // Manage open positions: check stop-loss / take-profit
    std::vector<Decision> manage_positions();

    const std::vector<Decision>& recent_decisions() const { return recent_; }

private:
    std::shared_ptr<Strategy>     strategy_;
    std::shared_ptr<RiskManager>  risk_;
    std::shared_ptr<OrderManager> orders_;
    std::shared_ptr<Account>      account_;
    std::shared_ptr<MarketData>   market_;

    std::vector<Decision> recent_;

    double compute_buy_quantity(const std::string& symbol, double price) const;
};
