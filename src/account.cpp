#include "account.h"
#include "logger.h"
#include <stdexcept>

Account::Account(std::shared_ptr<RobinhoodAPI> api) : api_(std::move(api)) {}

void Account::refresh() {
    // Fetch account list
    auto accounts_j = api_->get_accounts();
    if (!accounts_j.contains("results") || accounts_j["results"].empty()) {
        throw std::runtime_error("No account found");
    }

    auto& acct = accounts_j["results"][0];
    summary_.account_number = acct.value("account_number", "");
    summary_.account_url    = acct.value("url", "");
    summary_.cash           = std::stod(acct.value("cash", "0"));
    summary_.buying_power   = std::stod(acct.value("buying_power", "0"));

    // Fetch portfolio for equity
    try {
        auto port_j = api_->get_portfolio(summary_.account_number);
        summary_.equity = std::stod(port_j.value("equity", "0"));
    } catch (...) {
        summary_.equity = summary_.cash;
    }

    // Fetch positions
    summary_.positions.clear();
    auto pos_j = api_->get_positions(summary_.account_number);
    if (pos_j.contains("results")) {
        for (auto& p : pos_j["results"]) {
            double qty = std::stod(p.value("quantity", "0"));
            if (qty == 0.0) continue;

            Position pos;
            pos.quantity          = qty;
            pos.average_buy_price = std::stod(p.value("average_buy_price", "0"));
            pos.instrument_url    = p.value("instrument", "");
            pos.account_number    = summary_.account_number;

            // Extract symbol from instrument URL (last path segment before trailing /)
            // Instrument URL: https://api.robinhood.com/instruments/{id}/
            // We'll need a separate call to get the symbol, but for now store URL
            // The symbol is resolved lazily in the agent.
            pos.symbol = "";  // resolved by caller via get_instrument_by_symbol

            summary_.positions.push_back(pos);
        }
    }

    if (day_start_equity_ == 0.0)
        day_start_equity_ = summary_.equity;

    LOG_INFO("Account refreshed: equity=$" + std::to_string(summary_.equity)
             + " buying_power=$" + std::to_string(summary_.buying_power));
}

Position Account::get_position(const std::string& symbol) const {
    for (auto& p : summary_.positions)
        if (p.symbol == symbol) return p;
    return {};
}

bool Account::has_position(const std::string& symbol) const {
    for (auto& p : summary_.positions)
        if (p.symbol == symbol && p.quantity > 0.0) return true;
    return false;
}
