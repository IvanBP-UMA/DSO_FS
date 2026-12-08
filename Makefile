CC := gcc
CFLAGS := -Iinclude -D_FILE_OFFSET_BITS=64 -pthread
LDFLAGS := -pthread
LDLIBS := -lfuse

MOUNT_POINT := mount_point
SRC_DIR := src
OBJ_DIR := build
OUT_DIR := out
TARGET := $(OUT_DIR)/myfs_fuse

SRCS := $(SRC_DIR)/main.c $(SRC_DIR)/disk_access.c $(SRC_DIR)/myfs_ops.c
OBJS := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))

MKFS_SRC := $(SRC_DIR)/mkfs.c
MKFS_OBJ := $(OBJ_DIR)/mkfs.o

.PHONY: mount debug umount clean mkfs

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS) $(LDLIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean: 
	rm $(OBJ_DIR)/*.o
	rm $(TARGET)