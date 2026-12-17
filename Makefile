CXX       = clang++
BASEFLAGS = -std=c++23 -Wall -Wextra -Iinclude -MMD -MP
MODE     ?= debug
LDFLAGS   = -Llib 
LDLIBS    = -lpiper -lespeak-ng -lspeechPlayer -lucd -lopenjtalk -Wl,--start-group -lonnxruntime -Wl,--end-group -lpthread -lm -ldl -lpulse

ifeq ($(MODE), release)
	CXXFLAGS = $(BASEFLAGS) -O3 -DNDEBUG
else
	CXXFLAGS = $(BASEFLAGS) -g -O0 -fsanitize=address,undefined
endif

SRC      := $(shell find src -name '*.cpp')
OBJ      := $(patsubst src/%.cpp,bin/%.o,$(SRC))
DEP      := $(OBJ:.o=.d)
TARGET   := build/toxy

.PHONY: all clean run bear

all: $(TARGET)

bin/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

-include $(DEP)

run: $(TARGET)
	./$(TARGET)

bear: clean
	bear -- $(MAKE)

clean:
	rm -rf bin build
