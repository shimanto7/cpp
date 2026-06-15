#include "moving_average_strategy.h"
#include "market_data.h"
#include <map>
#include <numeric>
#include <stdexcept>

MovingAverageStrategy::MovingAverageStrategy(int short_window, int long_window)
    : short_window_(short_window), long_window_(long_window) {}

double MovingAverageStrategy::average(const std::vector<double>& v, int from, int count) {
    if (static_cast<int>(v.size()) < from + count) return 0.0;
    double sum = 0.0;
    for (int i = from; i < from + count; ++i) sum += v[i];
    return sum / count;
}

TradeSignal MovingAverageStrategy::evaluate(const std::string& symbol,
                                             const MarketData& data) {
    TradeSignal sig;
    sig.symbol = symbol;
    sig.signal = Signal::HOLD;

    auto closes = data.closing_prices(symbol, long_window_ + 1);
    if (static_cast<int>(closes.size()) < long_window_) {
        sig.reason = "Not enough history";
        return sig;
    }

    int n = static_cast<int>(closes.size());
    double short_ma = average(closes, n - short_window_, short_window_);
    double long_ma  = average(closes, n - long_window_,  long_window_);

    double prev_short_ma = prev_short_ma_.count(symbol) ? prev_short_ma_[symbol] : 0.0;
    double prev_long_ma  = prev_long_ma_.count(symbol)  ? prev_long_ma_[symbol]  : 0.0;

    prev_short_ma_[symbol] = short_ma;
    prev_long_ma_[symbol]  = long_ma;

    if (prev_short_ma == 0.0 || prev_long_ma == 0.0) {
        sig.reason = "Warming up indicators";
        return sig;
    }

    bool golden_cross = (prev_short_ma <= prev_long_ma) && (short_ma > long_ma);
    bool death_cross  = (prev_short_ma >= prev_long_ma) && (short_ma < long_ma);

    if (golden_cross) {
        sig.signal   = Signal::BUY;
        sig.strength = std::min(1.0, (short_ma - long_ma) / long_ma * 10.0);
        sig.reason   = "Golden cross: MA" + std::to_string(short_window_)
                     + "=" + std::to_string(short_ma)
                     + " crossed above MA" + std::to_string(long_window_)
                     + "=" + std::to_string(long_ma);
    } else if (death_cross) {
        sig.signal   = Signal::SELL;
        sig.strength = std::min(1.0, (long_ma - short_ma) / long_ma * 10.0);
        sig.reason   = "Death cross: MA" + std::to_string(short_window_)
                     + "=" + std::to_string(short_ma)
                     + " crossed below MA" + std::to_string(long_window_)
                     + "=" + std::to_string(long_ma);
    } else {
        sig.reason = "MA" + std::to_string(short_window_) + "=" + std::to_string(short_ma)
                   + " MA" + std::to_string(long_window_) + "=" + std::to_string(long_ma);
    }

    return sig;
}
