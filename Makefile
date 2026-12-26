CXX ?= g++
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Isrc

ifeq ($(OS),Windows_NT)
	TARGET := aerohop2060.exe
	TEST_TARGET := test_game.exe
	LDFLAGS := -lraylib -lopengl32 -lgdi32 -lwinmm
	RM_CMD := del /Q /F
else
	TARGET := aerohop2060
	TEST_TARGET := test_game
	LDFLAGS := -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
	RM_CMD := rm -f
endif

.PHONY: all test web clean

all: $(TARGET)

$(TARGET): src/main.cpp src/game.cpp src/game.hpp src/audio.cpp src/audio.hpp src/audio_synth.cpp src/audio_synth.hpp
	$(CXX) $(CXXFLAGS) src/main.cpp src/game.cpp src/audio.cpp src/audio_synth.cpp -o $(TARGET) $(LDFLAGS)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

$(TEST_TARGET): tests/test_game.cpp src/game.cpp src/game.hpp src/audio_synth.cpp src/audio_synth.hpp
	$(CXX) -std=c++20 -O2 -Wall -Wextra -Werror -Isrc tests/test_game.cpp src/game.cpp src/audio_synth.cpp -o $(TEST_TARGET)

web: src/main.cpp src/game.cpp src/game.hpp src/audio.cpp src/audio.hpp src/audio_synth.cpp src/audio_synth.hpp
	mkdir -p web
	em++ -std=c++20 -O2 -Wall -Wextra -DPLATFORM_WEB -Isrc src/main.cpp src/game.cpp src/audio.cpp src/audio_synth.cpp \
		-s USE_GLFW=3 -s ASYNCIFY -s INITIAL_MEMORY=67108864 \
		-lraylib -o web/index.html

clean:
	-$(RM_CMD) $(TARGET) $(TEST_TARGET) 2>nul || true
