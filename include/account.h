#pragma once
#include <string>
#include <vector>
#include <map>
#include <memory>
#include "robinhood_api.h"

struct Position {
    std::string symbol;
    double      quantity      = 0.0;
    double      average_buy_price = 0.0;
    double      current_price = 0.0;
    double      unrealized_pnl() const {
        return (current_price - average_buy_price) * quantity;
    }
    double      unrealized_pnl_pct() const {
        if (average_buy_price == 0.0) return 0.0;
        return (current_price - average_buy_price) / average_buy_price * 100.0;
    }
    std::string instrument_url;
    std::string account_number;
};

struct AccountSummary {
    std::string account_number;
    std::string account_url;
    double      equity         = 0.0;   // total portfolio value
    double      cash           = 0.0;
    double      buying_power   = 0.0;
    double      day_pnl        = 0.0;
    double      day_pnl_pct    = 0.0;
    std::vector<Position> positions;
};

class Account {
public:
    explicit Account(std::shared_ptr<RobinhoodAPI> api);

    void            refresh();
    AccountSummary  summary() const { return summary_; }
    Position        get_position(const std::string& symbol) const;
    bool            has_position(const std::string& symbol) const;
    double          buying_power() const { return summary_.buying_power; }
    double          equity()       const { return summary_.equity; }
    std::string     account_url()  const { return summary_.account_url; }
    std::string     account_number() const { return summary_.account_number; }

    // Track starting equity for daily P&L
    void set_day_start_equity(double v) { day_start_equity_ = v; }
    double day_pnl_pct() const {
        if (day_start_equity_ == 0.0) return 0.0;
        return (summary_.equity - day_start_equity_) / day_start_equity_ * 100.0;
    }

private:
    std::shared_ptr<RobinhoodAPI> api_;
    AccountSummary summary_;
    double day_start_equity_ = 0.0;
};
