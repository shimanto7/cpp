#pragma once
#include "strategy.h"
#include <map>
#include <string>
#include <vector>

// Golden cross / death cross strategy:
//   BUY  when short MA crosses above long MA
//   SELL when short MA crosses below long MA
class MovingAverageStrategy : public Strategy {
public:
    MovingAverageStrategy(int short_window = 10, int long_window = 30);

    std::string  name() const override { return "moving_average"; }
    TradeSignal  evaluate(const std::string& symbol,
                          const MarketData&  data) override;

private:
    int short_window_;
    int long_window_;

    std::map<std::string, double> prev_short_ma_;
    std::map<std::string, double> prev_long_ma_;

    static double average(const std::vector<double>& v, int from, int count);
};
