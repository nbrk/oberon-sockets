OBNC ?= obnc
CC ?= cc
AR ?= ar

OBNC_PATH := $(shell command -v $(OBNC))
OBNC_PREFIX := $(shell dirname "$$(dirname "$(OBNC_PATH)")")
OBNC_COMPILE ?= $(if $(OBNC_PATH),$(dir $(OBNC_PATH))obnc-compile,obnc-compile)
OBNC_LIBDIR := $(OBNC_PREFIX)/lib/obnc
OBNC_INCLUDEDIR := $(OBNC_PREFIX)/include

CFLAGS ?= -O2 -Wall -Wextra
CPPFLAGS += -I$(OBNC_INCLUDEDIR)

ARCHIVE := libsockets.a
OBJECTS := .obnc/BSDSockets.o .obnc/Sockets.o
HEADERS := .obnc/BSDSockets.h .obnc/Sockets.h

TEST_MODULES := \
	AddressTest UdpTest TcpServer TcpClient \
	LowLevelNegative HighLevelAssertClose HighLevelAssertConnect

EXAMPLE_MODULES := TcpEchoServer TcpEchoClient UdpEcho
EXAMPLE_TARGETS := $(addprefix examples/,$(EXAMPLE_MODULES))

OBNC_RUNTIME := $(OBNC_LIBDIR)/OBNC.o
OBNC_STDLIB := \
	$(OBNC_LIBDIR)/Out.o \
	$(OBNC_LIBDIR)/Files.o \
	$(OBNC_LIBDIR)/ext/extArgs.o

.PHONY: all test examples clean .obnc-dir

.obnc-dir:
	mkdir -p .obnc

all: $(ARCHIVE)

$(ARCHIVE): $(OBJECTS)
	$(AR) rcs $@ $^

# Grouped targets keep parallel builds from running obnc-compile twice for the
# same module.
.obnc/BSDSockets.h .obnc/BSDSockets.c &: BSDSockets.obn | .obnc-dir
	$(OBNC_COMPILE) BSDSockets.obn

.obnc/Sockets.h .obnc/Sockets.c &: Sockets.obn .obnc/BSDSockets.h | .obnc-dir
	$(OBNC_COMPILE) Sockets.obn

.obnc/BSDSockets.o: BSDSockets.c .obnc/BSDSockets.h | .obnc-dir
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ BSDSockets.c

.obnc/Sockets.o: .obnc/Sockets.c .obnc/Sockets.h .obnc/BSDSockets.h | .obnc-dir
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ .obnc/Sockets.c

.obnc/AddressTest.c: tests/AddressTest.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/UdpTest.c: tests/UdpTest.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/TcpServer.c: tests/TcpServer.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/TcpClient.c: tests/TcpClient.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/LowLevelNegative.c: tests/negative/LowLevelNegative.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/HighLevelAssertClose.c: tests/negative/HighLevelAssertClose.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/HighLevelAssertConnect.c: tests/negative/HighLevelAssertConnect.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/TcpEchoServer.c: examples/TcpEchoServer.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/TcpEchoClient.c: examples/TcpEchoClient.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/UdpEcho.c: examples/UdpEcho.obn $(HEADERS) | .obnc-dir
	$(OBNC_COMPILE) -e $<

.obnc/%.o: .obnc/%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(TEST_MODULES): %: .obnc/%.o $(ARCHIVE)
	$(CC) -o $@ $< $(ARCHIVE) $(OBNC_RUNTIME) $(OBNC_STDLIB) -lgc -lm

$(EXAMPLE_TARGETS): examples/%: .obnc/%.o $(ARCHIVE)
	$(CC) -o $@ $< $(ARCHIVE) $(OBNC_RUNTIME) $(OBNC_STDLIB) -lgc -lm

test: $(TEST_MODULES)
	@./tests/run_tests.sh

examples: $(EXAMPLE_TARGETS)

clean:
	rm -rf $(ARCHIVE) .obnc $(TEST_MODULES) $(EXAMPLE_TARGETS)
