PROJECT_ROOT = $(dir $(abspath $(lastword $(MAKEFILE_LIST))))

OBJS = tp-2025-1c-Capa-8.o

ifeq ($(BUILD_MODE),debug)
	CFLAGS += -g
else ifeq ($(BUILD_MODE),run)
	CFLAGS += -O2
else ifeq ($(BUILD_MODE),linuxtools)
	CFLAGS += -g -pg -fprofile-arcs -ftest-coverage
	LDFLAGS += -pg -fprofile-arcs -ftest-coverage
	EXTRA_CLEAN += tp-2025-1c-Capa-8.gcda tp-2025-1c-Capa-8.gcno $(PROJECT_ROOT)gmon.out
	EXTRA_CMDS = rm -rf tp-2025-1c-Capa-8.gcda
else
    $(error Build mode $(BUILD_MODE) not supported by this Makefile)
endif

all:	tp-2025-1c-Capa-8

tp-2025-1c-Capa-8:	$(OBJS)
	$(CXX) $(LDFLAGS) -o $@ $^
	$(EXTRA_CMDS)

%.o:	$(PROJECT_ROOT)%.cpp
	$(CXX) -c $(CFLAGS) $(CXXFLAGS) $(CPPFLAGS) -o $@ $<

%.o:	$(PROJECT_ROOT)%.c
	$(CC) -c $(CFLAGS) $(CPPFLAGS) -o $@ $<

clean:
	rm -fr tp-2025-1c-Capa-8 $(OBJS) $(EXTRA_CLEAN)
