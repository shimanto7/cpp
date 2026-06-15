#pragma once
#include <string>
#include <vector>
#include <deque>
#include <map>
#include <memory>
#include "robinhood_api.h"

struct Quote {
    std::string symbol;
    double      ask_price   = 0.0;
    double      bid_price   = 0.0;
    double      last_price  = 0.0;
    double      open_price  = 0.0;
    double      high_price  = 0.0;
    double      low_price   = 0.0;
    double      prev_close  = 0.0;
    double      volume      = 0.0;
    double      change_pct  = 0.0;
    bool        trading_halted = false;
    std::string updated_at;
};

struct Candle {
    std::string begins_at;
    double      open  = 0.0;
    double      high  = 0.0;
    double      low   = 0.0;
    double      close = 0.0;
    double      volume = 0.0;
};

class MarketData {
public:
    explicit MarketData(std::shared_ptr<RobinhoodAPI> api);

    void   refresh_quotes(const std::vector<std::string>& symbols);
    Quote  get_quote(const std::string& symbol) const;
    bool   has_quote(const std::string& symbol) const;

    // Fetch historical candles and store them for the given symbol
    void   fetch_history(const std::string& symbol,
                         const std::string& interval = "5minute",
                         const std::string& span     = "day");

    // Returns the last N closing prices for indicator calculation
    std::vector<double> closing_prices(const std::string& symbol, int n = 0) const;

    const std::map<std::string, Quote>& all_quotes() const { return quotes_; }

private:
    std::shared_ptr<RobinhoodAPI> api_;
    std::map<std::string, Quote>               quotes_;
    std::map<std::string, std::vector<Candle>> history_;
};
