#include "market_data.h"
#include "logger.h"
#include <stdexcept>
#include <algorithm>

MarketData::MarketData(std::shared_ptr<RobinhoodAPI> api) : api_(std::move(api)) {}

void MarketData::refresh_quotes(const std::vector<std::string>& symbols) {
    if (symbols.empty()) return;

    auto j = api_->get_quotes(symbols);
    if (!j.contains("results")) {
        LOG_WARN("get_quotes returned no results");
        return;
    }

    for (auto& q : j["results"]) {
        if (q.is_null()) continue;
        Quote quote;
        quote.symbol      = q.value("symbol", "");
        quote.ask_price   = std::stod(q.value("ask_price",        "0"));
        quote.bid_price   = std::stod(q.value("bid_price",        "0"));
        quote.last_price  = std::stod(q.value("last_trade_price", "0"));
        quote.prev_close  = std::stod(q.value("adjusted_previous_close", "0"));
        quote.updated_at  = q.value("updated_at", "");

        if (quote.prev_close > 0.0)
            quote.change_pct = (quote.last_price - quote.prev_close) / quote.prev_close * 100.0;

        // extended hours fallback
        if (quote.last_price == 0.0 && q.contains("last_extended_hours_trade_price")
                && !q["last_extended_hours_trade_price"].is_null()) {
            quote.last_price = std::stod(q["last_extended_hours_trade_price"].get<std::string>());
        }

        quotes_[quote.symbol] = quote;
    }
}

Quote MarketData::get_quote(const std::string& symbol) const {
    auto it = quotes_.find(symbol);
    if (it == quotes_.end()) return {};
    return it->second;
}

bool MarketData::has_quote(const std::string& symbol) const {
    return quotes_.count(symbol) > 0;
}

void MarketData::fetch_history(const std::string& symbol,
                                const std::string& interval,
                                const std::string& span) {
    auto j = api_->get_historicals(symbol, interval, span);

    std::vector<Candle> candles;
    if (j.contains("historicals")) {
        for (auto& h : j["historicals"]) {
            Candle c;
            c.begins_at = h.value("begins_at", "");
            c.open      = std::stod(h.value("open_price",  "0"));
            c.high      = std::stod(h.value("high_price",  "0"));
            c.low       = std::stod(h.value("low_price",   "0"));
            c.close     = std::stod(h.value("close_price", "0"));
            if (h.contains("volume") && !h["volume"].is_null())
                c.volume = h["volume"].get<double>();
            candles.push_back(c);
        }
    }

    history_[symbol] = std::move(candles);
    LOG_DEBUG("Fetched " + std::to_string(history_[symbol].size())
              + " bars for " + symbol);
}

std::vector<double> MarketData::closing_prices(const std::string& symbol, int n) const {
    auto it = history_.find(symbol);
    if (it == history_.end()) return {};

    const auto& candles = it->second;
    std::vector<double> closes;
    closes.reserve(candles.size());
    for (auto& c : candles) closes.push_back(c.close);

    if (n > 0 && static_cast<int>(closes.size()) > n)
        closes = std::vector<double>(closes.end() - n, closes.end());

    return closes;
}
