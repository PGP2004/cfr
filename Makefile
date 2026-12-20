CXX := g++
OMP := /opt/homebrew/opt/libomp

CXXFLAGS := -std=c++20 -Wall -Wextra -g -O3 -march=native -funroll-loops -fno-math-errno \
    -Xpreprocessor -fopenmp -I$(OMP)/include \
    -Icommon -Igames -Iabstraction -Isolver -Iarena \
    -Iexternal/tomlplusplus -Iexternal/hand-isomorphism/src

LDFLAGS := -Lexternal/hand-isomorphism -lhand_index \
    -L$(OMP)/lib -lomp -Wl,-rpath,$(OMP)/lib

OBJDIR := build/obj
HANDLIB := external/hand-isomorphism/libhand_index.a
obj = $(patsubst %.cpp,$(OBJDIR)/%.o,$(1))

# Folders in dependency order (each may use the ones above it)
COMMON_SRCS := $(wildcard common/*.cpp)
GAME_SRCS   := $(wildcard games/*.cpp)
ABSGAME_SRCS:= abstraction/abstract_game.cpp abstraction/action_tree.cpp
CLUST_SRCS  := $(filter-out $(ABSGAME_SRCS),$(wildcard abstraction/*.cpp))
POLICY_SRCS := solver/policy.cpp
SOLVER_SRCS := $(filter-out $(POLICY_SRCS),$(wildcard solver/*.cpp))
ARENA_SRCS  := $(wildcard arena/*.cpp)

# arena links only policy.o from solver/, never CFR
PLAY_OBJS   := $(call obj,$(COMMON_SRCS) $(GAME_SRCS) $(ABSGAME_SRCS) $(POLICY_SRCS))
TRAIN_OBJS  := $(PLAY_OBJS) $(call obj,$(SOLVER_SRCS))
ARENA_OBJS  := $(PLAY_OBJS) $(call obj,$(ARENA_SRCS))
CLUST_OBJS  := $(call obj,$(COMMON_SRCS) $(CLUST_SRCS))

DEPS := $(sort $(TRAIN_OBJS) $(ARENA_OBJS) $(CLUST_OBJS))
DEPS := $(DEPS:.o=.d)

all: train abstraction arena

train: build/train
arena: build/arena
abstraction: build/abstraction

build/train: $(TRAIN_OBJS) | $(HANDLIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

build/arena: $(ARENA_OBJS) | $(HANDLIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

build/abstraction: $(CLUST_OBJS) | $(HANDLIB)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

# Vendored hand-isomorphism library (C); built with its own Makefile.
$(HANDLIB):
	$(MAKE) -C external/hand-isomorphism libhand_index.a

$(OBJDIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

clean:
	rm -rf build

-include $(DEPS)

.PHONY: all train arena abstraction clean