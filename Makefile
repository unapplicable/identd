# Makefile for identd (C++)

CXX ?= clang++

CXXFLAGS_DEBUG = -Wall -Wextra -std=c++14 -g -DLINUX
CXXFLAGS_RELEASE = -Wall -Wextra -std=c++14 -O2 -march=native -DNDEBUG -DLINUX
CXXFLAGS_RELEASE_LTO = -Wall -Wextra -std=c++14 -O3 -flto -march=native -DNDEBUG -DLINUX \
                      -fstack-protector-strong -D_FORTIFY_SOURCE=2 -fPIE
LDFLAGS = -lpthread
LDFLAGS_LTO = -flto -pie -Wl,-z,relro,-z,now -lpthread
TEST_LDFLAGS = -lCatch2Main -lCatch2

CXXFLAGS = $(CXXFLAGS_DEBUG)

BUILD_DIR = build
BIN_DIR = bin

SOURCES = identd.cpp main.cpp
OBJECTS = $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(SOURCES))

SERVER_BIN = $(BIN_DIR)/identd
TEST_BIN = $(BIN_DIR)/test_identd

TEST_SOURCES = test_identd.cpp identd.cpp
TEST_OBJECTS = $(patsubst %.cpp,$(BUILD_DIR)/test_%.o,$(TEST_SOURCES))

all: $(SERVER_BIN)

release:
	@echo "Building optimized release..."
	@$(MAKE) clean
	@$(MAKE) CXXFLAGS="$(CXXFLAGS_RELEASE)" $(SERVER_BIN)

release-lto:
	@echo "Building LTO release..."
	@$(MAKE) clean
	@$(MAKE) CXXFLAGS="$(CXXFLAGS_RELEASE_LTO)" LDFLAGS="$(LDFLAGS_LTO)" $(SERVER_BIN)

$(SERVER_BIN): $(OBJECTS) | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(LDFLAGS)

$(TEST_BIN): $(TEST_OBJECTS) | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -o $@ $(TEST_OBJECTS) $(TEST_LDFLAGS)

test: $(TEST_BIN)
	$(TEST_BIN)

$(BUILD_DIR)/%.o: %.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/test_%.o: %.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR) $(BIN_DIR):
	mkdir -p $@

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

install: $(SERVER_BIN)
	install -d -m 755 /usr/local/bin
	install -m 755 $(SERVER_BIN) /usr/local/bin/identd
	install -m 644 identd.service /etc/systemd/system/

.PHONY: all test clean release release-lto install
