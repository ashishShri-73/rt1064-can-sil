# make            SocketCAN only (vcan0/vcan1/can0)
# make PCAN=1     also PEAK PCAN-Basic channels (needs PEAK chardev driver + libpcanbasic)
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
SRCS     := main.cpp can_bus.cpp socketcan_bus.cpp
LDLIBS   :=
ifeq ($(PCAN),1)
  SRCS     += pcan_bus.cpp
  CXXFLAGS += -DHAVE_PCANBASIC
  LDLIBS   += -lpcanbasic
endif

can_demo: $(SRCS) can_bus.hpp
	$(CXX) $(CXXFLAGS) $(SRCS) -o $@ $(LDLIBS)

clean:
	rm -f can_demo
.PHONY: clean
