#include "csim/collective.hpp"
#include "csim/config.hpp"
#include "csim/fabric.hpp"
#include "csim/tracer.hpp"

#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>

static int print_usage() {
    std::cerr <<
        "usage: csim [--config path] [--out path]\n"
        "  Reads a key=value config from --config (or stdin) and emits a JSONL\n"
        "  trace on --out (or stdout).\n";
    return 2;
}

int main(int argc, char** argv) {
    std::string cfg_path;
    std::string out_path;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            cfg_path = argv[++i];
        } else if (std::strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (std::strcmp(argv[i], "-h") == 0 || std::strcmp(argv[i], "--help") == 0) {
            return print_usage();
        } else {
            std::cerr << "unknown arg: " << argv[i] << "\n";
            return print_usage();
        }
    }

    try {
        csim::SimConfig cfg;
        if (cfg_path.empty()) {
            cfg = csim::parse_config(std::cin);
        } else {
            std::ifstream fin(cfg_path);
            if (!fin) {
                std::cerr << "cannot open config: " << cfg_path << "\n";
                return 1;
            }
            cfg = csim::parse_config(fin);
        }

        std::ofstream fout;
        std::ostream* out = &std::cout;
        if (!out_path.empty()) {
            fout.open(out_path);
            if (!fout) {
                std::cerr << "cannot open out: " << out_path << "\n";
                return 1;
            }
            out = &fout;
        }

        csim::write_header(*out, cfg);

        csim::Fabric fabric(cfg);
        csim::Tracer tracer(*out, cfg.trace_sample_every_us);
        csim::CollectiveRunner runner(cfg, fabric, tracer);
        const auto result = runner.run();

        // Final summary row as JSONL so Python can grab it without recomputing.
        *out << "{\"ev\":\"final\",\"bus_bw_gbps\":" << result.bus_bandwidth_gbps
             << ",\"iterations\":" << result.iter_latency_us.size() << "}\n";
    } catch (const std::exception& e) {
        std::cerr << "csim error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
