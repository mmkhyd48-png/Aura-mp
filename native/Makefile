CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
INCLUDES = -Iinclude -Ithird_party/opensa

opensa_population_test: tests/opensa_population_test.cpp third_party/opensa/PathNodes.cpp third_party/opensa/PopCycle.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $^ -o $@

opensa_audio_test: tests/opensa_audio_test.cpp third_party/opensa/AudioBank.cpp third_party/opensa/RadioStream.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $^ -o $@

audio_mixer_test: tests/audio_mixer_test.cpp third_party/opensa/AudioBank.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $^ -o $@

traffic_test: tests/traffic_test.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $^ -o $@

mta_socket_transport_test: tests/mta_socket_transport_test.cpp src/mta_session.cpp src/mta_socket_transport.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $^ -pthread -o $@

mta-tests: mta_socket_transport_test
	./mta_socket_transport_test

test-opensa: opensa_population_test opensa_audio_test audio_mixer_test traffic_test
	./opensa_population_test
	./opensa_audio_test
	./audio_mixer_test
	./traffic_test

.PHONY: test-opensa mta-tests clean
clean:
	rm -f opensa_population_test opensa_audio_test audio_mixer_test traffic_test mta_socket_transport_test
