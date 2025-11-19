CC ?= cc

# Try pkg-config first, fall back to common install paths
PKG_CFLAGS := $(shell pkg-config --cflags raylib 2>/dev/null)
PKG_LIBS := $(shell pkg-config --libs raylib 2>/dev/null)
ifeq ($(strip $(PKG_CFLAGS)),)
PKG_CFLAGS := -I/usr/local/include
endif
ifeq ($(strip $(PKG_LIBS)),)
PKG_LIBS := -L/usr/local/lib -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
endif

# Performance oriented flags
OPT_FLAGS ?= -O3 -march=native -pipe -flto -ffast-math
DEBUG_FLAGS ?= -g0
CFLAGS ?= $(OPT_FLAGS) $(DEBUG_FLAGS) $(PKG_CFLAGS)
LDFLAGS ?= $(PKG_LIBS) -flto

SRCS := raylib_demo.c
OBJS := $(SRCS:.c=.o)
TARGET := raylib_demo

.PHONY: all clean rebuild release

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

rebuild: clean all

clean:
	rm -f $(OBJS) $(TARGET)

# Usage hints
#  make -j$(nproc)
#  make CFLAGS='-O2 -g' LDFLAGS='-L/usr/local/lib -lraylib -lGL -lm'

# Release target: optimized, link-time optimized and stripped binary.
# Usage: `make release -j$(nproc)`
release: CFLAGS := $(OPT_FLAGS) $(PKG_CFLAGS)
release: LDFLAGS := $(PKG_LIBS) -flto -s
release: clean $(TARGET)

