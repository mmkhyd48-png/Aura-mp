CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
INCLUDES = -Iinclude -Ithird_party/opensa

opensa_population_test: tests/opensa_population_test.cpp third_party/opensa/PathNodes.cpp third_party/opensa/PopCycle.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $^ -o $@

opensa_audio_test: tests/opensa_audio_test.cpp third_party/opensa/AudioBank.cpp third_party/opensa/RadioStream.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $^ -o $@

test-opensa: opensa_population_test opensa_audio_test
	./opensa_population_test
	./opensa_audio_test

.PHONY: test-opensa clean
clean:
	rm -f opensa_population_test opensa_audio_test
