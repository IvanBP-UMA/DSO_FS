CC := gcc
INCLUDE_FLAGS := -Iinclude
CFLAGS := $(INCLUDE_FLAGS) -D_FILE_OFFSET_BITS=64 -pthread -Wall
LDFLAGS := -pthread
LDLIBS := -lfuse

MOUNT_POINT := mount_point
SRC_DIR := src
OBJ_DIR := build
OUT_DIR := out

TARGET := $(OUT_DIR)/myfs_fuse

SRCS := $(filter-out $(SRC_DIR)/mkfs.c,$(sort $(shell find $(SRC_DIR) -name '*.c')))
OBJS := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))

MKFS_SRC := $(SRC_DIR)/mkfs.c
MKFS_OBJ := $(OBJ_DIR)/mkfs.o
MKFS_TARGET := $(OUT_DIR)/mkfs

# mkfs default params
LABEL := MYFS
MB := 1
DB_SIZE := 4096
BACKING_FILE := $(OUT_DIR)/myfs

.PHONY: mount debug umount compile_mkfs mkfs clean clean_formatter clean_fs clean_all

# Main target. Compiles main.c
$(TARGET): $(OBJS) | $(OUT_DIR)
	$(CC) $(OBJS) -o $@ $(LDFLAGS) $(LDLIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c $< -o $@

# Create out directory
$(OUT_DIR):
	mkdir -p $(OUT_DIR)

# Create build directory
$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

# Compiles main.c and executes app, mounting fuse fs in mount_point
mount: $(TARGET) | $(MOUNT_POINT)
	./$(TARGET) $(BACKING_FILE) $(MOUNT_POINT)

# Same as previous one, but with fuse debug flags
debug: $(TARGET) | $(MOUNT_POINT)
	./$(TARGET) -d -f $(BACKING_FILE) $(MOUNT_POINT)

# Unmounts fuse fs
umount:
	fusermount -u $(MOUNT_POINT)

# Create mount directory
$(MOUNT_POINT):
	mkdir -p $(MOUNT_POINT)

# Compiles the fs formatter
compile_mkfs: $(MKFS_TARGET)

$(MKFS_TARGET): $(MKFS_OBJ) | $(OUT_DIR)
	$(CC) $(MKFS_OBJ) -o $@

$(MKFS_OBJ): $(MKFS_SRC) | $(OBJ_DIR)
	$(CC) $(INCLUDE_FLAGS) -c $< -o $@

# Create fs backing file
mkfs: $(MKFS_TARGET)
	-rm $(BACKING_FILE)
	./$(MKFS_TARGET) $(LABEL) $(MB) $(DB_SIZE) $(BACKING_FILE)

# Clean main.c compilation results
clean: 
	-rm -rf $(OBJ_DIR)/*
	-rm $(TARGET)

# Clean formatter compilation results
clean_formatter:
	-rm $(MKFS_TARGET)

# Clean fs backing file
clean_fs:
	-rm $(BACKING_FILE)

# Clean everything
clean_all: clean clean_formatter clean_fs