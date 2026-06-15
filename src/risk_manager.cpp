#include "risk_manager.h"
#include "logger.h"

RiskManager::RiskManager(const RiskConfig& cfg, std::shared_ptr<Account> account)
    : cfg_(cfg), account_(std::move(account)) {}

RiskDecision RiskManager::check_buy(const std::string& symbol,
                                     double quantity, double price,
                                     std::string& reason) {
    // Daily loss limit check
    if (daily_limit_breached()) {
        reason = "Daily loss limit reached; trading halted";
        return RiskDecision::DENY;
    }

    // Too many positions
    int open_pos = 0;
    for (auto& p : account_->summary().positions)
        if (p.quantity > 0.0) ++open_pos;

    if (open_pos >= cfg_.max_open_positions) {
        reason = "Max open positions (" + std::to_string(cfg_.max_open_positions) + ") reached";
        return RiskDecision::DENY;
    }

    // Position size check
    double order_value = quantity * price;
    double max_value   = max_position_value();
    if (order_value > max_value) {
        reason = "Order value $" + std::to_string(order_value)
               + " exceeds max position $" + std::to_string(max_value);
        return RiskDecision::DENY;
    }

    // Buying power check
    if (order_value > account_->buying_power()) {
        reason = "Insufficient buying power ($" + std::to_string(account_->buying_power()) + ")";
        return RiskDecision::DENY;
    }

    return RiskDecision::ALLOW;
}

RiskDecision RiskManager::check_sell(const std::string& symbol,
                                      double quantity, std::string& reason) {
    if (!account_->has_position(symbol)) {
        reason = "No position in " + symbol;
        return RiskDecision::DENY;
    }

    auto pos = account_->get_position(symbol);
    if (quantity > pos.quantity) {
        reason = "Sell qty " + std::to_string(quantity)
               + " > held qty " + std::to_string(pos.quantity);
        return RiskDecision::DENY;
    }

    return RiskDecision::ALLOW;
}

bool RiskManager::should_stop_loss(const std::string& symbol,
                                    double entry_price,
                                    double current_price) const {
    if (entry_price <= 0.0) return false;
    double loss_pct = (entry_price - current_price) / entry_price;
    return loss_pct >= cfg_.stop_loss_pct;
}

bool RiskManager::should_take_profit(const std::string& symbol,
                                      double entry_price,
                                      double current_price) const {
    if (entry_price <= 0.0) return false;
    double gain_pct = (current_price - entry_price) / entry_price;
    return gain_pct >= cfg_.take_profit_pct;
}

bool RiskManager::daily_limit_breached() const {
    return account_->day_pnl_pct() <= -(cfg_.daily_loss_limit * 100.0);
}
