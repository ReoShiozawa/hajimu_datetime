ifeq ($(shell uname -s),Darwin)
ICU_PREFIX ?= $(firstword $(wildcard /opt/homebrew/opt/icu4c /usr/local/opt/icu4c /usr))
CPPFLAGS += -isystem $(ICU_PREFIX)/include
LDLIBS += -L$(ICU_PREFIX)/lib -licui18n -licuuc -licudata
else ifeq ($(OS),Windows_NT)
LDLIBS += -licuin -licuuc -licudt
else
LDLIBS += -licui18n -licuuc -licudata
endif
HAJIMU ?= ../../../jp/nihongo
PYTHON ?= python3
ifeq ($(OS),Windows_NT)
CPPFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
else
PICFLAGS := -fPIC
endif
CXXFLAGS ?= -O2 -Wall -Wextra -std=c++17
TARGET := hajimu_datetime.hjp
.PHONY: all test
all: $(TARGET)
$(TARGET): plugin.cpp $(wildcard *.hpp *.h) Makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -I. $(PICFLAGS) -shared plugin.cpp $(LDFLAGS) $(LDLIBS) -o $@
test: all
	"$(PYTHON)" tests/regression.py "$(HAJIMU)"
	"$(PYTHON)" tests/monotonic.py "$(HAJIMU)"
