# SSA Tool Makefile
# Build the Self-extracting Secure Archive tool

# Compiler settings
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -O2
CXXFLAGS += -I./include

# OpenSSL paths (auto-detect for macOS Homebrew)
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
    # macOS with Homebrew
    OPENSSL_PREFIX := $(shell brew --prefix openssl 2>/dev/null || echo "/opt/homebrew/opt/openssl")
    CXXFLAGS += -I$(OPENSSL_PREFIX)/include
    LDFLAGS = -L$(OPENSSL_PREFIX)/lib -lssl -lcrypto
    # For static linking on macOS (optional)
    STATIC_LDFLAGS = -L$(OPENSSL_PREFIX)/lib $(OPENSSL_PREFIX)/lib/libssl.a $(OPENSSL_PREFIX)/lib/libcrypto.a
else
    # Linux
    LDFLAGS = -lssl -lcrypto
    # For static linking on Linux
    STATIC_LDFLAGS = -static -lssl -lcrypto -ldl -lpthread
endif

# Directories
SRC_DIR = src
INCLUDE_DIR = include
BUILD_DIR = build
BIN_DIR = bin

# Main tool source files (exclude sfx-stub.cpp)
MAIN_SOURCES = $(filter-out $(SRC_DIR)/sfx-stub.cpp, $(wildcard $(SRC_DIR)/*.cpp))
MAIN_OBJECTS = $(MAIN_SOURCES:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

# Stub source files (shared modules + stub entry point)
STUB_SOURCES = $(SRC_DIR)/crypto.cpp $(SRC_DIR)/sfx.cpp $(SRC_DIR)/extractor.cpp \
               $(SRC_DIR)/daemon.cpp $(SRC_DIR)/packer.cpp $(SRC_DIR)/sfx-stub.cpp
STUB_OBJECTS = $(BUILD_DIR)/crypto.o $(BUILD_DIR)/sfx.o $(BUILD_DIR)/extractor.o \
               $(BUILD_DIR)/daemon.o $(BUILD_DIR)/packer.o $(BUILD_DIR)/sfx-stub.o

# Target executables
TARGET = $(BIN_DIR)/ssa
STUB_TARGET = $(BIN_DIR)/ssa-stub

# Default target - build both main tool and stub
.PHONY: all
all: directories $(TARGET) $(STUB_TARGET)

# Build only the main tool
.PHONY: tool
tool: directories $(TARGET)

# Build only the stub
.PHONY: stub
stub: directories $(STUB_TARGET)

# Create directories
.PHONY: directories
directories:
	@mkdir -p $(BUILD_DIR)
	@mkdir -p $(BIN_DIR)

# Link main executable
$(TARGET): $(MAIN_OBJECTS)
	$(CXX) $(MAIN_OBJECTS) -o $@ $(LDFLAGS)
	@echo "Build complete: $@"

# Link stub executable (try static, fallback to dynamic)
$(STUB_TARGET): $(STUB_OBJECTS)
ifeq ($(UNAME_S),Darwin)
	# macOS: dynamic linking (static is complex on macOS)
	$(CXX) $(STUB_OBJECTS) -o $@ $(LDFLAGS)
else
	# Linux: try static linking for portability
	$(CXX) $(STUB_OBJECTS) -o $@ $(STATIC_LDFLAGS) 2>/dev/null || \
	$(CXX) $(STUB_OBJECTS) -o $@ $(LDFLAGS)
endif
	@echo "Build complete: $@"
	@ls -lh $@

# Compile source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Debug build
.PHONY: debug
debug: CXXFLAGS += -g -DDEBUG -O0
debug: all

# Release build with extra optimizations
.PHONY: release
release: CXXFLAGS += -O3 -DNDEBUG
release: all

# Clean build artifacts
.PHONY: clean
clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "Cleaned build artifacts"

# Install to system (requires sudo)
.PHONY: install
install: all
	install -m 755 $(TARGET) /usr/local/bin/ssa
	install -m 755 $(STUB_TARGET) /usr/local/lib/ssa-stub
	@echo "Installed ssa to /usr/local/bin/"
	@echo "Installed ssa-stub to /usr/local/lib/"

# Uninstall from system
.PHONY: uninstall
uninstall:
	rm -f /usr/local/bin/ssa
	rm -f /usr/local/lib/ssa-stub
	@echo "Uninstalled ssa and ssa-stub"

# Run tests
.PHONY: test
test: all
	@echo "Running tests..."
	./$(TARGET) --version
	./$(STUB_TARGET) --version
	@echo "Basic test passed"

# Test SFX workflow
.PHONY: test-sfx
test-sfx: all
	@echo "=== Testing SFX workflow ==="
	@mkdir -p /tmp/sfx_test_target
	@echo "Test content for SFX" > /tmp/sfx_test_source.txt
	@cp /tmp/sfx_test_source.txt /tmp/sfx_test_target/
	./$(TARGET) pack-sfx -f /tmp/sfx_test_source.txt -p "test123" -d 1 -t /tmp/sfx_test_target
	@echo "SFX package created successfully!"
	@ls -lh /tmp/sfx_test_source.txt.sfx

# Show help
.PHONY: help
help:
	@echo "SSA Tool Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all       - Build ssa tool and stub (default)"
	@echo "  tool      - Build only the main ssa tool"
	@echo "  stub      - Build only the SFX stub"
	@echo "  debug     - Build with debug symbols"
	@echo "  release   - Build with optimizations"
	@echo "  clean     - Remove build artifacts"
	@echo "  install   - Install to /usr/local (requires sudo)"
	@echo "  uninstall - Remove from /usr/local (requires sudo)"
	@echo "  test      - Run basic tests"
	@echo "  test-sfx  - Test SFX workflow"
	@echo "  help      - Show this help message"
	@echo ""
	@echo "Output files:"
	@echo "  bin/ssa       - Main command-line tool"
	@echo "  bin/ssa-stub  - Self-extracting stub executable"

# Dependencies (header files)
$(BUILD_DIR)/crypto.o: $(INCLUDE_DIR)/crypto.h $(INCLUDE_DIR)/common.h
$(BUILD_DIR)/packer.o: $(INCLUDE_DIR)/packer.h $(INCLUDE_DIR)/crypto.h $(INCLUDE_DIR)/common.h
$(BUILD_DIR)/extractor.o: $(INCLUDE_DIR)/extractor.h $(INCLUDE_DIR)/crypto.h $(INCLUDE_DIR)/packer.h $(INCLUDE_DIR)/daemon.h $(INCLUDE_DIR)/common.h
$(BUILD_DIR)/daemon.o: $(INCLUDE_DIR)/daemon.h $(INCLUDE_DIR)/common.h
$(BUILD_DIR)/sfx.o: $(INCLUDE_DIR)/sfx.h $(INCLUDE_DIR)/crypto.h $(INCLUDE_DIR)/packer.h $(INCLUDE_DIR)/extractor.h $(INCLUDE_DIR)/daemon.h $(INCLUDE_DIR)/common.h
$(BUILD_DIR)/sfx-stub.o: $(INCLUDE_DIR)/sfx.h $(INCLUDE_DIR)/crypto.h $(INCLUDE_DIR)/common.h
$(BUILD_DIR)/main.o: $(INCLUDE_DIR)/common.h $(INCLUDE_DIR)/crypto.h $(INCLUDE_DIR)/packer.h $(INCLUDE_DIR)/extractor.h $(INCLUDE_DIR)/daemon.h $(INCLUDE_DIR)/sfx.h
