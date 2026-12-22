TARGET_EXEC ?= iss.ddp

BUILD_DIR ?= ./build
SRC_DIRS ?= ./src

CC=zcc
AS=zcc

# fujinet-lib release, fetched into _libs/ on first build. Build with
# `defoogi make`: it mounts only this directory, so the lib lives here.
FUJINET_LIB_VERSION ?= 5.1.1
FNLIB_DIR := _libs/$(FUJINET_LIB_VERSION)-adam
FNLIB := $(FNLIB_DIR)/fujinet-adam-$(FUJINET_LIB_VERSION).lib
FNLIB_ZIP := _libs/fujinet-lib-adam-$(FUJINET_LIB_VERSION).zip
FNLIB_URL := https://github.com/FujiNetWIFI/fujinet-lib/releases/download/v$(FUJINET_LIB_VERSION)/fujinet-lib-adam-$(FUJINET_LIB_VERSION).zip
GIT_REVISION := $(shell git rev-parse --short HEAD)

SRCS := $(shell find $(SRC_DIRS) -name *.cpp -or -name *.c -or -name *.asm)
OBJS := $(SRCS:%=$(BUILD_DIR)/%.o)
DEPS := $(OBJS:.o=.d)

CFLAGS=+coleco -subtype=adam -DBUILD_ADAM -I$(FNLIB_DIR) -DGIT_REVISION=\"$(GIT_REVISION)\"
LDFLAGS=+coleco -subtype=adam -o$(TARGET_EXEC) -create-app -l$(FNLIB) -leos -lsmartkeys
ASFLAGS=+coleco -subtype=adam

INC_DIRS := $(shell find $(SRC_DIRS) -type d)
INC_FLAGS := $(addprefix -I,$(INC_DIRS))

$(BUILD_DIR)/$(TARGET_EXEC): $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS)

$(FNLIB):
	mkdir -p _libs
	curl -sfL $(FNLIB_URL) -o $(FNLIB_ZIP)
	unzip -o -q $(FNLIB_ZIP) -d $(FNLIB_DIR)

# c source
$(BUILD_DIR)/%.c.o: %.c $(FNLIB)
	$(MKDIR_P) $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# asm source
$(BUILD_DIR)/%.asm.o: %.asm
	$(MKDIR_P) $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

.PHONY: clean

clean:
	$(RM) -r iss* $(BUILD_DIR)

-include $(DEPS)

MKDIR_P ?= mkdir -p
