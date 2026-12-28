CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Iinclude
BUILD_DIR := build
TARGET := $(BUILD_DIR)/noche

# src/ 아래 모든 하위 디렉토리(lexer/, parser/, semantic/, interpreter/)를 재귀적으로 탐색.
# 새 역할별 폴더나 파일을 추가해도 Makefile을 수정할 필요 없이 자동으로 빌드에 포함됨.
SRCS := $(shell find src -name '*.cpp')
OBJS := $(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(SRCS))

.PHONY: all clean run test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

# src/lexer/lexer.cpp -> build/lexer/lexer.o 처럼 원래 하위 디렉토리 구조를 build/ 안에서도 그대로 유지
$(BUILD_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# build/noche $(FILE) 로 실행. 다른 파일은 make run FILE=path/to/program.nch
FILE ?= examples/factorial.nch
run: all
	$(TARGET) $(FILE)

# 회귀 테스트: tests/ok, tests/err 의 .nch 를 실행해 .expected 와 비교
test: all
	bash tests/run_tests.sh $(TARGET)

clean:
	rm -rf $(BUILD_DIR)
