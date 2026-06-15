#include "rsi_strategy.h"
#include "market_data.h"
#include <cmath>
#include <numeric>

RSIStrategy::RSIStrategy(int period, double oversold, double overbought)
    : period_(period), oversold_(oversold), overbought_(overbought) {}

double RSIStrategy::compute_rsi(const std::vector<double>& prices, int period) {
    if (static_cast<int>(prices.size()) < period + 1) return 50.0;

    double avg_gain = 0.0, avg_loss = 0.0;

    // First RSI: simple average of first `period` changes
    for (int i = 1; i <= period; ++i) {
        double change = prices[i] - prices[i - 1];
        if (change > 0) avg_gain += change;
        else            avg_loss -= change;
    }
    avg_gain /= period;
    avg_loss /= period;

    // Wilder's smoothing for remaining bars
    for (int i = period + 1; i < static_cast<int>(prices.size()); ++i) {
        double change = prices[i] - prices[i - 1];
        double gain   = (change > 0) ? change : 0.0;
        double loss   = (change < 0) ? -change : 0.0;
        avg_gain = (avg_gain * (period - 1) + gain) / period;
        avg_loss = (avg_loss * (period - 1) + loss) / period;
    }

    if (avg_loss == 0.0) return 100.0;
    double rs = avg_gain / avg_loss;
    return 100.0 - (100.0 / (1.0 + rs));
}

TradeSignal RSIStrategy::evaluate(const std::string& symbol, const MarketData& data) {
    TradeSignal sig;
    sig.symbol = symbol;
    sig.signal = Signal::HOLD;

    auto closes = data.closing_prices(symbol, period_ + 2);
    if (static_cast<int>(closes.size()) < period_ + 1) {
        sig.reason = "Not enough history for RSI-" + std::to_string(period_);
        return sig;
    }

    double rsi     = compute_rsi(closes, period_);
    double prev    = prev_rsi_.count(symbol) ? prev_rsi_[symbol] : rsi;
    prev_rsi_[symbol] = rsi;

    sig.reason = "RSI(" + std::to_string(period_) + ")=" + std::to_string(rsi);

    if (prev >= oversold_ && rsi < oversold_) {
        // Entering oversold zone
        sig.signal   = Signal::BUY;
        sig.strength = (oversold_ - rsi) / oversold_;
        sig.reason   += " crossed into oversold (<" + std::to_string(oversold_) + ")";
    } else if (rsi <= oversold_) {
        sig.signal   = Signal::BUY;
        sig.strength = 0.5;
        sig.reason   += " oversold";
    } else if (prev <= overbought_ && rsi > overbought_) {
        // Entering overbought zone
        sig.signal   = Signal::SELL;
        sig.strength = (rsi - overbought_) / (100.0 - overbought_);
        sig.reason   += " crossed into overbought (>" + std::to_string(overbought_) + ")";
    } else if (rsi >= overbought_) {
        sig.signal   = Signal::SELL;
        sig.strength = 0.5;
        sig.reason   += " overbought";
    }

    return sig;
}
