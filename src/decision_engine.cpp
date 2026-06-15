#include "decision_engine.h"
#include "logger.h"
#include <cmath>

DecisionEngine::DecisionEngine(std::shared_ptr<Strategy>      strategy,
                                std::shared_ptr<RiskManager>   risk,
                                std::shared_ptr<OrderManager>  orders,
                                std::shared_ptr<Account>       account,
                                std::shared_ptr<MarketData>    market)
    : strategy_(std::move(strategy)),
      risk_(std::move(risk)),
      orders_(std::move(orders)),
      account_(std::move(account)),
      market_(std::move(market)) {}

double DecisionEngine::compute_buy_quantity(const std::string& symbol, double price) const {
    if (price <= 0.0) return 0.0;
    double max_value = risk_->max_position_value();
    // Cap at 90% of max to leave buffer for price slippage
    double order_value = max_value * 0.9;
    // Also cap at available buying power
    order_value = std::min(order_value, account_->buying_power() * 0.9);
    double qty = std::floor(order_value / price * 100.0) / 100.0;  // 2 decimals
    return qty;
}

std::vector<Decision> DecisionEngine::run_cycle(const std::vector<std::string>& symbols) {
    std::vector<Decision> decisions;

    for (const auto& sym : symbols) {
        auto signal = strategy_->evaluate(sym, *market_);
        if (signal.signal == Signal::HOLD) continue;

        Decision d;
        d.symbol = sym;
        d.action = signal.signal;
        d.reason = signal.reason;

        Quote q = market_->get_quote(sym);
        d.price  = q.last_price;

        if (signal.signal == Signal::BUY) {
            d.quantity = compute_buy_quantity(sym, d.price);
            if (d.quantity <= 0.0) {
                d.reason = "Computed zero quantity for " + sym;
                decisions.push_back(d);
                continue;
            }

            std::string deny_reason;
            auto decision = risk_->check_buy(sym, d.quantity, d.price, deny_reason);
            if (decision == RiskDecision::DENY) {
                d.reason = "RISK BLOCK: " + deny_reason;
                LOG_WARN("Risk blocked BUY " + sym + ": " + deny_reason);
                decisions.push_back(d);
                continue;
            }

            try {
                d.order_id = orders_->buy_market(sym, d.quantity);
                d.executed = true;
                LOG_INFO("Executed BUY " + std::to_string(d.quantity) + " " + sym
                         + " @ ~$" + std::to_string(d.price)
                         + " | " + signal.reason);
            } catch (const std::exception& e) {
                d.reason = "Order failed: " + std::string(e.what());
                LOG_ERROR("BUY order failed for " + sym + ": " + e.what());
            }

        } else if (signal.signal == Signal::SELL) {
            auto pos = account_->get_position(sym);
            if (pos.quantity <= 0.0) {
                d.reason = "No position to sell for " + sym;
                decisions.push_back(d);
                continue;
            }
            d.quantity = pos.quantity;

            std::string deny_reason;
            auto decision = risk_->check_sell(sym, d.quantity, deny_reason);
            if (decision == RiskDecision::DENY) {
                d.reason = "RISK BLOCK: " + deny_reason;
                decisions.push_back(d);
                continue;
            }

            try {
                d.order_id = orders_->sell_market(sym, d.quantity);
                d.executed = true;
                LOG_INFO("Executed SELL " + std::to_string(d.quantity) + " " + sym
                         + " @ ~$" + std::to_string(d.price)
                         + " | " + signal.reason);
            } catch (const std::exception& e) {
                d.reason = "Order failed: " + std::string(e.what());
                LOG_ERROR("SELL order failed for " + sym + ": " + e.what());
            }
        }

        decisions.push_back(d);
    }

    recent_ = decisions;
    return decisions;
}

std::vector<Decision> DecisionEngine::manage_positions() {
    std::vector<Decision> exits;

    for (auto& pos : account_->summary().positions) {
        if (pos.quantity <= 0.0 || pos.symbol.empty()) continue;

        Quote q = market_->get_quote(pos.symbol);
        if (q.last_price <= 0.0) continue;

        bool stop  = risk_->should_stop_loss(pos.symbol, pos.average_buy_price, q.last_price);
        bool take  = risk_->should_take_profit(pos.symbol, pos.average_buy_price, q.last_price);

        if (stop || take) {
            std::string reason = stop
                ? ("Stop-loss triggered: entry=$" + std::to_string(pos.average_buy_price)
                   + " current=$" + std::to_string(q.last_price))
                : ("Take-profit triggered: entry=$" + std::to_string(pos.average_buy_price)
                   + " current=$" + std::to_string(q.last_price));

            LOG_INFO(reason + " | " + pos.symbol);

            Decision d;
            d.symbol   = pos.symbol;
            d.action   = Signal::SELL;
            d.quantity = pos.quantity;
            d.price    = q.last_price;
            d.reason   = reason;

            try {
                d.order_id = orders_->sell_market(pos.symbol, pos.quantity);
                d.executed = true;
            } catch (const std::exception& e) {
                d.reason += " | Order failed: " + std::string(e.what());
                LOG_ERROR("Exit order failed for " + pos.symbol + ": " + e.what());
            }

            exits.push_back(d);
        }
    }

    return exits;
}
