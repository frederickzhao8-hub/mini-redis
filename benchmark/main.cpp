#include <algorithm>
#include <atomic>
#include <chrono>
#include <exception>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <numeric>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "mini_redis/client/resp_client.h"
#include "mini_redis/protocol/resp_value.h"

namespace {

struct BenchmarkOptions {
    std::string host = "127.0.0.1";
    int port = 6379;
    std::size_t requests = 100000;
    std::size_t clients = 50;
    std::size_t pipeline = 1;
    std::size_t data_size = 16;
    std::string command = "SET";
};

std::string uppercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return value;
}

void print_help() {
    std::cout
        << "mini_redis_benchmark [options]\n"
        << "  --host <ip>           Target host (default 127.0.0.1)\n"
        << "  --port <port>         Target port (default 6379)\n"
        << "  --requests <n>        Total requests (default 100000)\n"
        << "  --clients <n>         Parallel clients (default 50)\n"
        << "  --pipeline <n>        Pipeline depth (default 1)\n"
        << "  --data-size <bytes>   Payload size for SET (default 16)\n"
        << "  --command <SET|GET|PING> Benchmark command (default SET)\n";
}

BenchmarkOptions parse_args(int argc, char* argv[]) {
    BenchmarkOptions options;
    for (int index = 1; index < argc; ++index) {
        const std::string arg = argv[index];
        auto require_value = [&](const std::string& name) -> std::string {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for " + name);
            }
            return argv[++index];
        };

        if (arg == "--help" || arg == "-h") {
            print_help();
            std::exit(0);
        } else if (arg == "--host") {
            options.host = require_value(arg);
        } else if (arg == "--port") {
            options.port = std::stoi(require_value(arg));
        } else if (arg == "--requests") {
            options.requests = static_cast<std::size_t>(std::stoull(require_value(arg)));
        } else if (arg == "--clients") {
            options.clients = static_cast<std::size_t>(std::stoull(require_value(arg)));
        } else if (arg == "--pipeline") {
            options.pipeline = static_cast<std::size_t>(std::stoull(require_value(arg)));
        } else if (arg == "--data-size") {
            options.data_size = static_cast<std::size_t>(std::stoull(require_value(arg)));
        } else if (arg == "--command") {
            options.command = uppercase(require_value(arg));
        } else {
            throw std::runtime_error("unknown option: " + arg);
        }
    }

    if (options.clients == 0 || options.pipeline == 0 || options.requests == 0) {
        throw std::runtime_error("requests, clients, and pipeline must be greater than zero");
    }
    if (options.command != "SET" && options.command != "GET" && options.command != "PING") {
        throw std::runtime_error("command must be SET, GET, or PING");
    }
    return options;
}

std::vector<std::string> build_command(const BenchmarkOptions& options,
                                       std::size_t request_id,
                                       const std::string& value) {
    if (options.command == "PING") {
        return {"PING"};
    }
    const std::string key = "bench:key:" + std::to_string(request_id);
    if (options.command == "SET") {
        return {"SET", key, value};
    }
    return {"GET", key};
}

void validate_response(const mini_redis::protocol::RespValue& value) {
    if (value.type == mini_redis::protocol::RespType::Error) {
        throw std::runtime_error("server returned error: " + value.string_value);
    }
}

void prepare_get_dataset(const BenchmarkOptions& options, const std::string& value) {
    if (options.command != "GET") {
        return;
    }

    mini_redis::client::RespClient client(options.host, options.port);
    client.connect();

    const std::size_t preload_pipeline = std::min<std::size_t>(options.pipeline, 64);
    std::size_t next_id = 0;
    while (next_id < options.requests) {
        const std::size_t batch = std::min(preload_pipeline, options.requests - next_id);
        std::vector<std::vector<std::string>> commands;
        commands.reserve(batch);
        for (std::size_t offset = 0; offset < batch; ++offset) {
            commands.push_back({"SET", "bench:key:" + std::to_string(next_id + offset), value});
        }
        client.send_pipeline(commands);
        for (const auto& response : client.read_responses(batch)) {
            validate_response(response);
        }
        next_id += batch;
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        const BenchmarkOptions options = parse_args(argc, argv);
        const std::string value(options.data_size, 'x');

        prepare_get_dataset(options, value);

        std::atomic<std::size_t> request_cursor{0};
        std::vector<std::thread> workers;
        workers.reserve(options.clients);
        std::mutex latency_mutex;
        std::vector<double> latencies_ms;
        latencies_ms.reserve(options.requests);
        std::atomic<std::size_t> completed{0};

        const auto started = std::chrono::steady_clock::now();

        for (std::size_t worker_index = 0; worker_index < options.clients; ++worker_index) {
            static_cast<void>(worker_index);
            workers.emplace_back([&]() {
                mini_redis::client::RespClient client(options.host, options.port);
                client.connect();

                std::vector<double> local_latencies;
                local_latencies.reserve(options.requests / options.clients + 1);

                while (true) {
                    const std::size_t begin = request_cursor.fetch_add(options.pipeline);
                    if (begin >= options.requests) {
                        break;
                    }
                    const std::size_t batch = std::min(options.pipeline, options.requests - begin);

                    std::vector<std::vector<std::string>> commands;
                    commands.reserve(batch);
                    for (std::size_t offset = 0; offset < batch; ++offset) {
                        commands.push_back(build_command(options, begin + offset, value));
                    }

                    const auto batch_start = std::chrono::steady_clock::now();
                    client.send_pipeline(commands);
                    const auto responses = client.read_responses(batch);
                    const auto batch_end = std::chrono::steady_clock::now();
                    for (const auto& response : responses) {
                        validate_response(response);
                    }

                    const double total_ms =
                        std::chrono::duration<double, std::milli>(batch_end - batch_start).count();
                    const double per_request_ms = total_ms / static_cast<double>(batch);
                    for (std::size_t offset = 0; offset < batch; ++offset) {
                        local_latencies.push_back(per_request_ms);
                    }
                    completed.fetch_add(batch);
                }

                std::lock_guard<std::mutex> lock(latency_mutex);
                latencies_ms.insert(latencies_ms.end(), local_latencies.begin(), local_latencies.end());
            });
        }

        for (auto& worker : workers) {
            worker.join();
        }

        const auto finished = std::chrono::steady_clock::now();
        const double seconds =
            std::chrono::duration<double>(finished - started).count();
        const double throughput = static_cast<double>(completed.load()) / seconds;

        std::sort(latencies_ms.begin(), latencies_ms.end());
        const auto percentile = [&](double ratio) -> double {
            if (latencies_ms.empty()) {
                return 0.0;
            }
            const std::size_t index = static_cast<std::size_t>(ratio * (latencies_ms.size() - 1));
            return latencies_ms[index];
        };
        const double average_latency =
            latencies_ms.empty() ? 0.0
                                 : std::accumulate(latencies_ms.begin(), latencies_ms.end(), 0.0) /
                                       static_cast<double>(latencies_ms.size());

        std::cout << "====== mini_redis benchmark ======\n"
                  << completed.load() << " requests completed in " << std::fixed << std::setprecision(3)
                  << seconds << " seconds\n"
                  << options.clients << " parallel clients\n"
                  << options.pipeline << " pipeline depth\n"
                  << options.data_size << " bytes payload\n"
                  << "command: " << options.command << '\n'
                  << "host: " << options.host << " port: " << options.port << "\n\n"
                  << "Summary:\n"
                  << "  throughput: " << std::setprecision(2) << throughput << " requests/sec\n"
                  << "  average latency: " << average_latency << " ms\n"
                  << "  p50 latency: " << percentile(0.50) << " ms\n"
                  << "  p95 latency: " << percentile(0.95) << " ms\n"
                  << "  p99 latency: " << percentile(0.99) << " ms\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "mini_redis_benchmark failed: " << ex.what() << '\n';
        return 1;
    }
}
