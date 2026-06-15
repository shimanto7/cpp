#pragma once
#include <string>
#include <vector>
#include <memory>

class MarketData;

enum class Signal { BUY, SELL, HOLD };

struct TradeSignal {
    std::string symbol;
    Signal      signal    = Signal::HOLD;
    double      strength  = 0.0;   // 0-1 confidence
    std::string reason;
};

class Strategy {
public:
    virtual ~Strategy() = default;
    virtual std::string    name() const = 0;
    virtual TradeSignal    evaluate(const std::string& symbol,
                                    const MarketData&  data) = 0;
    virtual void           on_config(const std::vector<std::pair<std::string,std::string>>& params) {}
};
