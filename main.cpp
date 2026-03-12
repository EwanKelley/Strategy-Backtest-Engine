#include <iostream>
#include <fstream>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>

enum {
    BUY, SELL
};

struct Bar{
    std::string date;
    double close, high, low, open, volume;
};

std::vector<Bar> bars;

struct Trade{
    int type;
    std::string date;
    double price, vol;
};

class Broker{
    public:
        std::vector<Trade> trades;
        std::vector<Bar> ticker;
        std::vector<double> dailyValue;
        std::vector<int> crossDays;
        std::vector<double> dailyReturns;
        double balance;
        double sharesOwned;

    double pValue(int day){
        if (sharesOwned != 0){
            return balance + sharesOwned * ticker[day].close;
        } else {
            return balance;
        }
    }

    void executeTrade(int day, double volume, int type){
        if (day + 1 >= (int)ticker.size()) return;
        Trade trade = {type, ticker[day].date, ticker[day+1].open, volume};
        trades.push_back(trade);
        if (type == BUY){
            if (balance - volume*ticker[day+1].open < 0){
                std::cerr << "overspend" << std::endl;
                return;
            }
            balance -= ticker[day+1].open * volume;
            sharesOwned += volume;
        } else if (type == SELL){
            if (sharesOwned - volume < 0){
                std::cerr << "oversell" << std::endl;
                return;
            }
            balance += ticker[day+1].open * volume;
            sharesOwned -= volume;
        }
    }
};

void importData(const char* filename){
    int line = 0;
    std::string date;
    std::string datavalues[5];
    std::ifstream infile;
    infile.open(filename);
    if (!infile.is_open()){
        std::cerr << "Error opening file" << std::endl;
        return;
    }

    std::string data;
    while (std::getline(infile, data)){
        ++line;
        if(line >= 4){
            std::stringstream ss(data);
            std::getline(ss, date, ',');
            int datapoint = 0;
            while (std::getline(ss, datavalues[datapoint], ',')){
                datapoint++;
            }
            bars.push_back({date, std::stod(datavalues[0]), std::stod(datavalues[1]), std::stod(datavalues[2]), std::stod(datavalues[3]), std::stod(datavalues[4])});
        }
    }
    infile.close();
}

double movingAverage(std::vector<Bar> data, int period, int day){
    double sum = 0;
    for (int i = 0; i < period; i++){
        sum += data[day-i].close;
    }
    return sum/period;
}

std::vector<int> findCrosses(std::vector<Bar> bars, int shortPeriod, int longPeriod){
    std::vector<int> crossDays;
    double lastShortSMA, lastLongSMA;
    double shortSMA, longSMA;
    
    for(int i = 0; i < bars.size(); i++){
        if (i >= longPeriod){
            lastShortSMA = shortSMA;
            lastLongSMA = longSMA;
            shortSMA = movingAverage(bars, shortPeriod, i);
            longSMA = movingAverage(bars, longPeriod, i);
            if (lastShortSMA < lastLongSMA && shortSMA > longSMA)
                crossDays.push_back(i);
            if (lastShortSMA > lastLongSMA && shortSMA < longSMA)
                crossDays.push_back(-i);
        }
    }
    return crossDays;
}

void tradeSignal(Broker* broker, int signal){
    if (signal > 0){
        broker->executeTrade(signal, broker->balance/broker->ticker[signal+1].open, BUY);
    } else if (signal < 0){
        broker->executeTrade(abs(signal), broker->sharesOwned, SELL);
    }
}

double sharpe(Broker broker){
    double mean = std::accumulate(broker.dailyReturns.begin(), broker.dailyReturns.end(), 0.0) / broker.dailyReturns.size();
    double variance = 0.0;
    for (auto ret : broker.dailyReturns){
        variance += std::pow(ret - mean, 2);
    }
    variance /= broker.dailyReturns.size();
    return std::sqrt(variance);
}

void managePortfolio(Broker* broker){
    for (int i = 0; i < broker->ticker.size(); i++){
        for (int j = 0; j < broker->crossDays.size(); j++){
            if (i == abs(broker->crossDays[j])){
                tradeSignal(broker, broker->crossDays[j]);
            }
        }
        broker->dailyValue.push_back(broker->pValue(i));
        if (i > 0){
            broker->dailyReturns.push_back((broker->dailyValue[i] - broker->dailyValue[i-1]) / broker->dailyValue[i-1]);
        }
    }
}

void buyAndHold(Broker* broker){
    broker->executeTrade(0, 1000/broker->ticker[1].open, BUY);
    for (int i = 0; i < broker->ticker.size(); i++){
        broker->dailyValue.push_back(broker->pValue(i));
        if (i > 0){
            broker->dailyReturns.push_back((broker->dailyValue[i] - broker->dailyValue[i-1]) / broker->dailyValue[i-1]);
        }
    }
}

int main(int argc, char* argv[]){
    importData(argv[1]);
    Broker broker;
    broker.sharesOwned = 0;
    broker.balance = 1000;
    broker.ticker = bars;
    broker.crossDays = findCrosses(bars, 10, 50);
    broker.crossDays.erase(broker.crossDays.begin());
    if (broker.crossDays[0] < 0)
        broker.crossDays.erase(broker.crossDays.begin());
    for (int i = 0; i < broker.crossDays.size(); i++){
        std::cout << broker.crossDays[i] << ", ";
//        tradeSignal(&broker, broker.crossDays[i]);
    }
    std::cout << std::endl;

    std::cout << "Without trades: " << (1000/bars[abs(broker.crossDays[1])].close) * bars.back().close << std::endl;

    broker.executeTrade(bars.size() - 2, broker.sharesOwned, SELL);
    std::cout << "With trades: " << broker.balance << std::endl;

    managePortfolio(&broker);
    double sharpeRatio = sharpe(broker);
    std::cout << sharpeRatio * std::sqrt(252) << std::endl;

    Broker buyHold;
    buyHold.sharesOwned = 0;
    buyHold.balance = 1000;
    buyHold.ticker = bars;
    buyAndHold(&buyHold);
 
    std::cout << sharpe(buyHold) * std::sqrt(252) << std::endl;

    return 0;
}
