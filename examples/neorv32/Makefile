# Xcrcind self-test and benchmark for the NEORV32.
#
#   1. Copy ../../rtl/neorv32_cpu_alu_cfu.vhd over $(NEORV32_HOME)/rtl/core/neorv32_cpu_alu_cfu.vhd
#   2. Enable the CFU in your processor instance: RISCV_ISA_Xcfu => true
#   3. make NEORV32_HOME=/path/to/neorv32 clean_all exe        (bootloader upload)
#      make NEORV32_HOME=/path/to/neorv32 SIM=1 clean_all install sim             (GHDL)

MARCH = rv32imc_zicsr_zifencei
EFFORT = -O2
USER_FLAGS += -Wl,--defsym,__neorv32_rom_size=32k
USER_FLAGS += -Wl,--defsym,__neorv32_ram_size=8k
ifdef SIM
USER_FLAGS += -DSIM
endif

NEORV32_HOME ?= ../../../neorv32
include $(NEORV32_HOME)/sw/common/common.mk
