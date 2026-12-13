// Single-cycle 32x32 carry-less multiplier with clmul/clmulh/clmulr selection
// (what a non-iterative Zbc datapath would need). Registered in and out.
module clmul_par(input clk, input [1:0] op, input [31:0] a, input [31:0] b, output reg [31:0] y);
  reg [31:0] ra, rb; reg [1:0] rop;
  reg [63:0] p; integer i;
  always @* begin
    p = 64'd0;
    for (i = 0; i < 32; i = i + 1) if (rb[i]) p = p ^ ({32'd0, ra} << i);
  end
  always @(posedge clk) begin
    ra <= a; rb <= b; rop <= op;
    case (rop) 2'd0: y <= p[31:0]; 2'd1: y <= p[63:32]; default: y <= p[62:31]; endcase
  end
endmodule
