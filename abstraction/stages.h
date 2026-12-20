#pragma once
#include "config.h"
#include "layout.h"

#include <filesystem>
#include <vector>

// Everything a stage needs: the settings, and the directory it reads/writes.
struct ClusterJob {
    ClusterConfig params;
    AbstractionDir dir;
};

// One step of the abstraction pipeline (the list is in src/main.cpp). Each stage reads earlier stages'
// outputs from disk, so a stage whose outputs all exist is already done.
struct Stage {
    const char* name;
    std::vector<std::filesystem::path> outputs;
    void (*run)(const ClusterJob&);
};

