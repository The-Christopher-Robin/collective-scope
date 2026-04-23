#include "csim/config.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace csim {

namespace {

std::string trim(std::string s) {
    auto not_space = [](int c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

bool to_bool(const std::string& v) {
    return v == "1" || v == "true" || v == "TRUE" || v == "True" || v == "yes";
}

CollectiveOp parse_op(const std::string& v) {
    if (v == "allreduce") return CollectiveOp::AllReduce;
    if (v == "allgather") return CollectiveOp::AllGather;
    if (v == "reducescatter") return CollectiveOp::ReduceScatter;
    throw std::invalid_argument("unknown collective op: " + v);
}

CollectiveAlgo parse_algo(const std::string& v) {
    if (v == "ring") return CollectiveAlgo::Ring;
    if (v == "tree") return CollectiveAlgo::Tree;
    throw std::invalid_argument("unknown collective algo: " + v);
}

std::vector<std::string> split_commas(const std::string& s) {
    std::vector<std::string> out;
    std::string acc;
    for (char c : s) {
        if (c == ',') {
            out.push_back(trim(acc));
            acc.clear();
        } else {
            acc.push_back(c);
        }
    }
    if (!acc.empty()) out.push_back(trim(acc));
    return out;
}

}  // namespace

SimConfig parse_config(std::istream& in) {
    SimConfig cfg;
    std::string line;
    int lineno = 0;

    while (std::getline(in, line)) {
        lineno++;
        auto t = trim(line);
        if (t.empty() || t[0] == '#') continue;

        auto eq = t.find('=');
        if (eq == std::string::npos) {
            throw std::invalid_argument("config line " + std::to_string(lineno) +
                                        " missing '=': " + t);
        }
        std::string key = trim(t.substr(0, eq));
        std::string val = trim(t.substr(eq + 1));

        try {
            if (key == "num_ranks") cfg.num_ranks = std::stoul(val);
            else if (key == "link_bandwidth_gbps") cfg.link_bandwidth_gbps = std::stod(val);
            else if (key == "link_base_latency_us") cfg.link_base_latency_us = std::stod(val);
            else if (key == "link_queue_depth_bytes") cfg.link_queue_depth_bytes = std::stod(val);
            else if (key == "message_bytes") cfg.message_bytes = std::stoull(val);
            else if (key == "chunk_bytes") cfg.chunk_bytes = std::stoull(val);
            else if (key == "op") cfg.op = parse_op(val);
            else if (key == "algo") cfg.algo = parse_algo(val);
            else if (key == "num_iterations") cfg.num_iterations = std::stoi(val);
            else if (key == "host.numa_pin") cfg.host.numa_pin = std::stoi(val);
            else if (key == "host.cpu_affinity") cfg.host.cpu_affinity = std::stoi(val);
            else if (key == "host.qp_batch") cfg.host.qp_batch = std::stoi(val);
            else if (key == "host.zero_copy") cfg.host.zero_copy = std::stoi(val);
            else if (key == "dcqcn.kmin_bytes") cfg.dcqcn.kmin_bytes = std::stod(val);
            else if (key == "dcqcn.kmax_bytes") cfg.dcqcn.kmax_bytes = std::stod(val);
            else if (key == "dcqcn.pmax") cfg.dcqcn.pmax = std::stod(val);
            else if (key == "dcqcn.alpha_init") cfg.dcqcn.alpha_init = std::stod(val);
            else if (key == "dcqcn.g") cfg.dcqcn.g = std::stod(val);
            else if (key == "dcqcn.rate_ai_gbps") cfg.dcqcn.rate_ai_gbps = std::stod(val);
            else if (key == "dcqcn.pfc_threshold_bytes") cfg.dcqcn.pfc_threshold_bytes = std::stod(val);
            else if (key == "dcqcn.pfc_resume_bytes") cfg.dcqcn.pfc_resume_bytes = std::stod(val);
            else if (key == "incast_phase") cfg.incast_phase = to_bool(val);
            else if (key == "trace_sample_every_us") cfg.trace_sample_every_us = std::stoi(val);
            else if (key == "seed") cfg.seed = std::stoull(val);
            else if (key == "slow_link") {
                auto parts = split_commas(val);
                if (parts.size() != 3) throw std::invalid_argument("slow_link expects src,dst,bandwidth_gbps");
                cfg.slow_links.push_back({std::stoul(parts[0]), std::stoul(parts[1]), std::stod(parts[2])});
            } else if (key == "straggler") {
                auto parts = split_commas(val);
                if (parts.size() != 2) throw std::invalid_argument("straggler expects rank,delay_us");
                cfg.stragglers.push_back({std::stoul(parts[0]), std::stod(parts[1])});
            } else {
                throw std::invalid_argument("unknown key: " + key);
            }
        } catch (const std::exception& e) {
            throw std::invalid_argument("config line " + std::to_string(lineno) +
                                        " (" + key + "): " + e.what());
        }
    }

    if (cfg.num_ranks < 2) throw std::invalid_argument("num_ranks must be >= 2");
    if (cfg.link_bandwidth_gbps <= 0.0) throw std::invalid_argument("link_bandwidth_gbps must be > 0");
    if (cfg.message_bytes == 0) throw std::invalid_argument("message_bytes must be > 0");

    return cfg;
}

void write_header(std::ostream& out, const SimConfig& cfg) {
    out << "{\"ev\":\"header\""
        << ",\"num_ranks\":" << cfg.num_ranks
        << ",\"bandwidth_gbps\":" << cfg.link_bandwidth_gbps
        << ",\"message_bytes\":" << cfg.message_bytes
        << ",\"iterations\":" << cfg.num_iterations
        << ",\"algo\":\""
        << (cfg.algo == CollectiveAlgo::Ring ? "ring" : "tree") << "\""
        << ",\"op\":\""
        << (cfg.op == CollectiveOp::AllReduce ? "allreduce"
            : cfg.op == CollectiveOp::AllGather ? "allgather" : "reducescatter")
        << "\"}"
        << '\n';
}

}  // namespace csim
