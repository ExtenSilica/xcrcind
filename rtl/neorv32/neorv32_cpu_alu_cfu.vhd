-- ================================================================================ --
-- Xcrcind - CRC instructions for industrial protocols                              --
-- NEORV32 Custom Functions Unit (CFU) implementation                               --
-- -------------------------------------------------------------------------------- --
-- Drop-in replacement for rtl/core/neorv32_cpu_alu_cfu.vhd of the NEORV32 RISC-V    --
-- processor (https://github.com/stnolting/neorv32). Entity name and ports follow   --
-- the NEORV32 CFU interface of v1.13.8.2. rs3_i is part of that port and is not    --
-- an operand. The v1.13.7.6 file remains at rtl/neorv32_cpu_alu_cfu.vhd.           --
--                                                                                  --
-- Instructions (R-type, opcode CUSTOM-0 = 0001011, funct7 = 0000000):              --
--   funct3 000  crc16m.b  rd = CRC-16/MODBUS(rs1[15:0], rs2[7:0])                  --
--   funct3 001  crc16m.h  rd = CRC-16/MODBUS(rs1[15:0], rs2[7:0], rs2[15:8])       --
--   funct3 010  crc16m.w  rd = CRC-16/MODBUS(rs1[15:0], rs2 bytes 0..3)            --
--   funct3 100  crc32.b   rd = CRC-32(rs1, rs2[7:0])                               --
--   funct3 101  crc32.h   rd = CRC-32(rs1, rs2[7:0], rs2[15:8])                    --
--   funct3 110  crc32.w   rd = CRC-32(rs1, rs2 bytes 0..3)                         --
--   funct3 011/111, funct7 /= 0, other opcodes: reserved -> illegal instruction    --
--                                                                                  --
-- CRC-16/MODBUS: reflected polynomial 0xA001 (0x8005). CRC-32: reflected           --
-- polynomial 0xEDB88320 (0x04C11DB7, IEEE 802.3). The instructions update a raw    --
-- CRC state; initial value and final XOR are handled by software (see docs).       --
--                                                                                  --
-- Latency: 1 cycle after start (result registered). All CRC logic is a pure XOR    --
-- network between rs1/rs2 and the result register.                                 --
-- -------------------------------------------------------------------------------- --
-- SPDX-License-Identifier: Apache-2.0                                              --
-- ================================================================================ --

library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity neorv32_cpu_alu_cfu is
  port (
    -- global control --
    clk_i    : in  std_ulogic; -- global clock, rising edge
    rstn_i   : in  std_ulogic; -- global reset, low-active, async
    -- request --
    start_i  : in  std_ulogic;                     -- start trigger, single-shot
    inst_i   : in  std_ulogic_vector(31 downto 0); -- full instruction word
    rs1_i    : in  std_ulogic_vector(31 downto 0); -- register source operand 1
    rs2_i    : in  std_ulogic_vector(31 downto 0); -- register source operand 2
    rs3_i    : in  std_ulogic_vector(31 downto 0); -- unused by Xcrcind (v1.13.8.2)
    -- response --
    result_o : out std_ulogic_vector(31 downto 0); -- operation result
    valid_o  : out std_ulogic                      -- operation done; result valid
  );
end entity;

architecture neorv32_cpu_alu_cfu_xcrcind_rtl of neorv32_cpu_alu_cfu is

  -- encoding --
  constant opcode_custom0_c : std_ulogic_vector(6 downto 0) := "0001011";
  constant funct7_xcrcind_c : std_ulogic_vector(6 downto 0) := "0000000";

  -- polynomials (reflected / LSB-first form) --
  constant poly16_c : std_ulogic_vector(15 downto 0) := x"A001"; -- CRC-16/MODBUS (0x8005)
  constant poly32_c : std_ulogic_vector(31 downto 0) := x"EDB88320"; -- CRC-32 (0x04C11DB7)

  -- one byte through a reflected CRC-16 --
  function crc16_byte_f(crc : std_ulogic_vector(15 downto 0); data : std_ulogic_vector(7 downto 0))
    return std_ulogic_vector is
    variable c : std_ulogic_vector(15 downto 0);
  begin
    c := crc xor (x"00" & data);
    for i in 0 to 7 loop
      if (c(0) = '1') then
        c := ('0' & c(15 downto 1)) xor poly16_c;
      else
        c := '0' & c(15 downto 1);
      end if;
    end loop;
    return c;
  end function;

  -- one byte through a reflected CRC-32 --
  function crc32_byte_f(crc : std_ulogic_vector(31 downto 0); data : std_ulogic_vector(7 downto 0))
    return std_ulogic_vector is
    variable c : std_ulogic_vector(31 downto 0);
  begin
    c := crc xor (x"000000" & data);
    for i in 0 to 7 loop
      if (c(0) = '1') then
        c := ('0' & c(31 downto 1)) xor poly32_c;
      else
        c := '0' & c(31 downto 1);
      end if;
    end loop;
    return c;
  end function;

  -- decode --
  signal funct3 : std_ulogic_vector(2 downto 0);
  signal legal  : std_ulogic;

  -- combinational results --
  signal c16_b, c16_h, c16_w : std_ulogic_vector(15 downto 0);
  signal c32_b, c32_h, c32_w : std_ulogic_vector(31 downto 0);
  signal res_nxt             : std_ulogic_vector(31 downto 0);

  -- result register --
  signal done : std_ulogic;
  signal res  : std_ulogic_vector(31 downto 0);

begin

  -- Instruction Decode ---------------------------------------------------------------------
  -- -------------------------------------------------------------------------------------------
  funct3 <= inst_i(14 downto 12);
  legal  <= '1' when (inst_i(6 downto 0) = opcode_custom0_c) and
                     (inst_i(31 downto 25) = funct7_xcrcind_c) and
                     (funct3(1 downto 0) /= "11") else '0'; -- funct3 = 011 and 111 are reserved


  -- CRC Datapath (pure XOR network) --------------------------------------------------------
  -- -------------------------------------------------------------------------------------------
  c16_b <= crc16_byte_f(rs1_i(15 downto 0), rs2_i(7 downto 0));
  c16_h <= crc16_byte_f(c16_b, rs2_i(15 downto 8));
  c16_w <= crc16_byte_f(crc16_byte_f(c16_h, rs2_i(23 downto 16)), rs2_i(31 downto 24));

  c32_b <= crc32_byte_f(rs1_i, rs2_i(7 downto 0));
  c32_h <= crc32_byte_f(c32_b, rs2_i(15 downto 8));
  c32_w <= crc32_byte_f(crc32_byte_f(c32_h, rs2_i(23 downto 16)), rs2_i(31 downto 24));

  with funct3 select res_nxt <=
    x"0000" & c16_b when "000",
    x"0000" & c16_h when "001",
    x"0000" & c16_w when "010",
    c32_b           when "100",
    c32_h           when "101",
    c32_w           when "110",
    (others => '0') when others;


  -- Result Register ------------------------------------------------------------------------
  -- -------------------------------------------------------------------------------------------
  result_reg: process(rstn_i, clk_i)
  begin
    if (rstn_i = '0') then
      done <= '0';
      res  <= (others => '0');
    elsif rising_edge(clk_i) then
      done <= start_i and legal; -- reserved encodings never complete -> CPU raises illegal instruction
      if (start_i = '1') and (legal = '1') then
        res <= res_nxt;
      end if;
    end if;
  end process;

  result_o <= res;
  valid_o  <= done;

end architecture;
