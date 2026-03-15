TOOLCHAIN := ../external/riscv-gnu-toolchain/bin
CC        := $(TOOLCHAIN)/riscv64-unknown-elf-gcc
OBJCOPY   := $(TOOLCHAIN)/riscv64-unknown-elf-objcopy
OBJDUMP   := $(TOOLCHAIN)/riscv64-unknown-elf-objdump
READELF   := $(TOOLCHAIN)/riscv64-unknown-elf-readelf

CFLAGS := -march=rv32imac -mabi=ilp32 -O2 -Wall -Werror \
          -nostdlib -ffreestanding -fno-pic -no-pie
LDFLAGS := -T user.ld

FSDIR := ../filesystem

# All .c files in this directory become programs
SRCS := $(wildcard *.c)
BINS := $(SRCS:.c=.bin)
ELFS := $(SRCS:.c=.elf)

all: $(BINS)
	@echo "Built: $(BINS)"

# Compile to ELF, then extract flat binary
%.elf: %.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

%.bin: %.elf
	$(OBJCOPY) -O binary $< $@
	cp $@ $(FSDIR)/$*

# Inspect the ELF
inspect-%: %.elf
	$(READELF) -h $<
	$(READELF) -l $<
	$(OBJDUMP) -d $<

clean:
	rm -f $(ELFS) $(BINS)
	@for b in $(BINS); do rm -f $(FSDIR)/$${b%.bin}; done

.PHONY: all clean
