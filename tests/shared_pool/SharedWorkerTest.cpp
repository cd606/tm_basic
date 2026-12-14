#include <tm_kit/basic/RealTimeSharedPoolExecutor.hpp>
#include <tm_kit/infra/SynchronousRunner.hpp>
#include <algorithm>
#include <stdexcept>
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)
#include <chrono>
#include <future>

namespace infra = dev::cd606::tm::infra;
using namespace std::chrono_literals;
struct Env : dev::cd606::tm::basic::RealTimeSharedPoolExecutorComponent, infra::graph_check_components::DontCheckConnections {
    using TimePointType = std::chrono::system_clock::time_point;
    using IDType = int;
    using IDHash = std::hash<int>;
    static constexpr bool CheckTime = false;
    static TimePointType resolveTime() { return std::chrono::system_clock::now(); }
    static TimePointType resolveTime(TimePointType t) { return t; }
    static int new_id() { return 1; }
    static bool less_comparison_id(int a, int b) { return a < b; }
    void finalizeEnvironment() {}
    void log(infra::LogLevel, std::string const &) {}
};
using M = infra::RealTimeApp<Env>;
using Params = infra::LiftParameters<M::TimePoint>;
template <class T>
T get(std::future<T> &future) {
    if (future.wait_for(5s) != std::future_status::ready) { throw std::runtime_error("exporter dispatch timed out"); }
    return future.get();
}
void sharedWorkerAndFIFO() {
    Env env;
    std::vector<int> a, b, c, synchronous;
    std::vector<std::thread::id> threads;
    std::thread::id syncThread;
    std::promise<void> done;
    auto complete = done.get_future();
    int received = 0;
    auto record = [&](std::vector<int> &values, int value) {
        values.push_back(value); threads.push_back(std::this_thread::get_id());
        if (++received == 12) { done.set_value(); }
    };
    auto first = M::simpleExporter<int>([&](M::InnerData<int> &&input) { record(a, input.timedData.value); }, Params().SuggestThreaded(true));
    auto second = M::pureExporter<int>([&](int value) { record(b,value); }, Params().SuggestThreaded(true));
    auto action = M::liftPure1<int>([&](int value) { record(c,value); return value; }, Params().SuggestThreaded(true));
    auto sync = M::pureExporter<int>([&](int value) { syncThread = std::this_thread::get_id(); synchronous.push_back(value); });
    auto input = M::triggerImporter<int,false>();
    infra::AppRunner<M> runner(&env);
    auto source = runner.importerAsSource("input", std::get<0>(input));
    runner.exportItem("first", first, source.clone());
    runner.execute("action", action, source.clone());
    runner.exportItem("second", second, source.clone());
    runner.exportItem("synchronous", sync, source.clone());
    runner.finalize();
    for (int value : {1,2,3,4}) { std::get<1>(input)(int(value)); }
    get(complete);
    CHECK((a == std::vector<int>{1,2,3,4}));
    CHECK(a == b && b == c && c == synchronous);
    CHECK(syncThread == std::this_thread::get_id());
    CHECK(threads[0] != syncThread);
    CHECK(std::all_of(threads.begin(), threads.end(), [&](auto id) { return id == threads[0]; }));
}

int main() {
    namespace basic = dev::cd606::tm::basic;
    basic::SharedThreadPoolConfig cfg;
    cfg.threadCount = 1;
    basic::SharedThreadPool::configure(cfg);
    sharedWorkerAndFIFO();
}
