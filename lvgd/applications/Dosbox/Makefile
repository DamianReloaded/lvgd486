
################################################################
#
# LVGD486 - DOSBox
# Native DOS interpreter
#
################################################################

# Build configuration: debug or release.
MODE ?= release

# Assembly output: 0 = disabled, 1 = enabled.
ASSEMBLY ?= 0

# Strict 32-bit i486 architecture.
ARCH_FLAGS = -m32 -march=i486 -mtune=i486

TOOLCHAIN = /usr/local/gcc-5.4.0/bin
TOOLCHAIN_ROOT = $(abspath $(TOOLCHAIN)/..)

CC = $(TOOLCHAIN)/gcc
CXX = $(TOOLCHAIN)/g++

# GCC version and target architecture.
GCC_VERSION = $(shell $(CXX) -dumpversion)
GCC_TARGET = $(shell $(CXX) -dumpmachine)

# C++ standard library directories.
GCC_INCLUDE = $(TOOLCHAIN_ROOT)/include/c++/$(GCC_VERSION)

CXX_INCLUDE_FLAGS = \
	-isystem $(GCC_INCLUDE) \
	-isystem $(GCC_INCLUDE)/$(GCC_TARGET) \
	-isystem $(GCC_INCLUDE)/backward

# Common compiler flags.
COMMON_CFLAGS = $(ARCH_FLAGS) -Wall -DLINUX -pthread
COMMON_CXXFLAGS = $(ARCH_FLAGS) -Wall -std=gnu++17 $(CXX_INCLUDE_FLAGS) -pthread

# Select build mode.
ifeq ($(MODE),debug)
	CFLAGS = $(COMMON_CFLAGS) -O0 -g -gdwarf-2
	CXXFLAGS = $(COMMON_CXXFLAGS) -O0 -g -gdwarf-2
	LDFLAGS = $(ARCH_FLAGS) -pthread -static -g
else ifeq ($(MODE),release)
	CFLAGS = $(COMMON_CFLAGS) -O2 -DNDEBUG
	CXXFLAGS = $(COMMON_CXXFLAGS) -O2 -DNDEBUG
	LDFLAGS = $(ARCH_FLAGS) -pthread -static -s
else
	$(error Invalid MODE '$(MODE)'. Use MODE=debug or MODE=release)
endif

# Include paths.
CPPFLAGS = -Iinclude -Isrc -Ivgd

# Libraries.
LIBS = -lm -lz

# Output.
O = linux
TARGET = $(O)/dosbox
ASM_DIR = $(O)/assembly

# Source discovery.
C_SOURCES = $(shell find src vgd -type f -name '*.c' 2>/dev/null)
CXX_SOURCES = $(shell find src vgd -type f -name '*.cpp' 2>/dev/null)
ASM_SOURCES = $(shell find src vgd -type f -name '*.S' 2>/dev/null)

# Object files.
C_OBJECTS = $(patsubst %.c,$(O)/%.o,$(C_SOURCES))
CXX_OBJECTS = $(patsubst %.cpp,$(O)/%.o,$(CXX_SOURCES))
ASM_OBJECTS = $(patsubst %.S,$(O)/%.o,$(ASM_SOURCES))

OBJS = $(C_OBJECTS) $(CXX_OBJECTS) $(ASM_OBJECTS)

# Default target.
all: $(TARGET) assembly-output

# Generate GCC assembly listings only when enabled.
ifeq ($(ASSEMBLY),1)
ASM_LISTINGS = $(patsubst %.cpp,$(ASM_DIR)/%.s,$(CXX_SOURCES))

assembly-output: $(ASM_LISTINGS)

$(ASM_DIR)/%.s: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fverbose-asm -S $< -o $@
else
assembly-output:
endif

# Link executable.
$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) $^ -o $@ $(LIBS)

# Compile C source files.
$(O)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# Compile C++ source files.
$(O)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

# Compile preprocessed GNU assembly source files.
$(O)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# Display discovered sources.
sources:
	@echo "C sources:"
	@printf '%s\n' $(C_SOURCES)
	@echo
	@echo "C++ sources:"
	@printf '%s\n' $(CXX_SOURCES)
	@echo
	@echo "Assembly sources:"
	@printf '%s\n' $(ASM_SOURCES)

# Clean build files.
clean:
	rm -rf $(O)
	rm -f *~ *.o

.PHONY: all clean sources assembly-output
