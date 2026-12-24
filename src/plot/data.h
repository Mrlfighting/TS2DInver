#pragma once
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace plot {
namespace fs = std::filesystem;

struct Point { double x, y; };
using Triangle = std::array<Point,3>;
using Mesh = std::vector<Triangle>;

struct Frame {
    int step;  // 0 is the optional initial model, excluded from RMS ranking.
    double rms;
    size_t mesh;
    std::vector<double> rho;
};

struct Run {
    std::string name, mode, initial;
    std::vector<Mesh> meshes;
    std::vector<Frame> frames;
    std::vector<Point> stations;
    std::vector<std::vector<Point>> boundaries;
    std::vector<std::string> warnings;
};

Run read_run(const fs::path& dir,int through=0);
size_t write_plots(const Run& run, const fs::path& out);
} // namespace plot
