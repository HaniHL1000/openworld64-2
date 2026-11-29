BUILD_DIR=build
include $(N64_INST)/include/n64.mk

OBJS = $(BUILD_DIR)/main.o

all: openworld.z64

openworld.z64: N64_ROM_TITLE = "Open World 64"

$(BUILD_DIR)/openworld.elf: $(OBJS)

clean:
	rm -rf $(BUILD_DIR) *.z64

-include $(wildcard $(BUILD_DIR)/*.d)

.PHONY: all clean
