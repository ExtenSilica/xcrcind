> Medições históricas do SoC anterior; os números atuais estão no README e na página da extensão.

# Xcrcind — resumo em português

Extensão RISC-V customizada com seis instruções de CRC para protocolos industriais: **CRC-16/MODBUS** (Modbus RTU) e **CRC-32** (Ethernet, zlib, PNG, verificação de firmware). Cada instrução processa 1, 2 ou 4 bytes de uma vez e leva 1 ciclo na implementação de referência.

- **Codificação:** tipo R, opcode CUSTOM-0, `funct7 = 0`. `funct3` escolhe a instrução: 000/001/010 para `crc16m.b/.h/.w`, 100/101/110 para `crc32.b/.h/.w`. Os valores 011 e 111 são reservados e geram instrução ilegal.
- **Modelo de programação:** `rd = f(rs1, rs2)`, sem estado novo e sem CSRs. `rs1` é o estado do CRC e `rs2` traz os dados, com o byte menos significativo processado primeiro.
- **Codificações reservadas no NEORV32:** a CFU não tem como recusar a instrução na decodificação. Ela simplesmente nunca sinaliza `valid`, e o monitor de execução do NEORV32 aborta a instrução depois de 512 ciclos (2^9, `alu_cp_tmo_c = 9` na v1.13.7.6). Só então gera a exceção de instrução ilegal. Medido no testbench do NEORV32: 995 ciclos contra 483 de uma instrução recusada na decodificação, ou seja, 512 ciclos a mais. O resultado arquitetural é o especificado, mas com atraso. Não use a exceção para detectar a extensão: a disponibilidade deve vir da configuração conhecida da plataforma. O bit da CFU no CSR `mxisa` só indica que existe alguma CFU, não que ela implementa a Xcrcind.
- **Hardware:** `rtl/neorv32_cpu_alu_cfu.vhd` substitui a CFU do processador NEORV32 (VHDL). Ocupa 540 LUT4 e 33 flip-flops no Lattice ECP5. Dentro do NEORV32 completo, acrescenta 518 LUT4 e 67 flip-flops, sem BRAM nem DSP. Em três execuções de place-and-route, ela nunca virou o caminho crítico (`synthesis.md`).
- **Software:** `sw/xcrcind.h` traz os intrínsecos via `.insn`, que funcionam no GCC e no Clang sem modificação, funções para buffers e um modelo em software idêntico ao hardware.
- **Verificação:** modelo de referência em Python conferido com o `zlib` e com quadros Modbus publicados, testes em C, testbench VHDL no GHDL e firmware rodando no NEORV32 completo em simulação.

- **Comparação com o Zbc:** no mesmo NEORV32, a Xcrcind é cerca de 5 vezes mais rápida que a extensão ratificada Zbc (multiplicação sem carry) para CRC-32 e CRC-16/MODBUS. O Zbc do NEORV32 ocupa menos LUTs (225 contra 518), porque seu multiplicador é iterativo. Detalhes em [`comparison.md`](comparison.md).

Especificação completa (em inglês): [`spec.md`](spec.md). Medições: [`benchmarks.md`](benchmarks.md).
