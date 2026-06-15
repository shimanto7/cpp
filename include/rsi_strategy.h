#pragma once
#include "strategy.h"
#include <map>

// RSI-based strategy:
//   BUY  when RSI crosses below oversold threshold
//   SELL when RSI crosses above overbought threshold
class RSIStrategy : public Strategy {
public:
    RSIStrategy(int period = 14, double oversold = 30.0, double overbought = 70.0);

    std::string  name() const override { return "rsi"; }
    TradeSignal  evaluate(const std::string& symbol,
                          const MarketData&  data) override;

private:
    int    period_;
    double oversold_;
    double overbought_;

    std::map<std::string, double> prev_rsi_;

    static double compute_rsi(const std::vector<double>& prices, int period);
};
