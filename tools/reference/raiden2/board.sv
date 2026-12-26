// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The CPU board of MiSTer-devel's Arcade-Raiden2_MiSTer (its V30, RAM and COP), for a run in simulation (sim.cpp).
// Not here: the picture's side, and the Z80 (T80 is VHDL): the sound link and the blank are the harness's. The ROMs answer in one clock.
module board (
    input  wire        clk,
    input  wire        reset,
    input  wire        dx,
    input  wire        vblank,
    input  wire [15:0] random,   // what the COP's random numbers are for this frame (build.sh puts it in the core's place)
    input  wire  [7:0] p1, p2,
    input  wire [15:0] dips, system,
    output wire        snd_rd, snd_wr,
    output wire  [4:1] snd_addr,
    output wire [15:0] snd_wdata,
    input  wire [15:0] snd_rdata,
    output wire        ce, stopped, picture, // (stopped: by the COP; picture: the sprites handed over)
    output wire        rd, wr, code,
    output wire [19:0] addr
);
    reg [15:0] rom [0:1048575];
    ssbus_if ss[0:15]();
    genvar g;
    generate
        for (g = 0; g < 16; g = g + 1) begin : g_ss
            assign ss[g].data = 0;
            assign ss[g].addr = 0;
            assign ss[g].select = 8'hFF;
            assign ss[g].write = 0;
            assign ss[g].read = 0;
            assign ss[g].query = 0;
        end
    endgenerate

    // (Raiden DX's second megabyte is at 600000 on the core's side)
    function [19:0] place(input [23:0] a);
        place = a[22] ? {1'b1, a[19:1]} : {1'b0, a[19:1]};
    endfunction
    wire [23:0] ma, ca;
    wire mreq, creq;
    reg mready, cready;
    reg [15:0] mdata, cdata;
    always @(posedge clk) begin
        mready <= mreq & ~mready & ~reset;
        cready <= creq & ~cready & ~reset;
        mdata <= rom[place(ma)];
        cdata <= rom[place(ca)];
    end

    Raiden2_main_top #(.SS_IDX_SPR(7), .SS_IDX_CPU(8), .SS_IDX_BANK(3), .SS_IDX_COPA(11), .SS_IDX_COPR(15)) u_main (
        .board_dx(dx), .clk(clk), .reset(reset), .pause(1'b0), .clk_sel(3'd0),
        .p1_input(p1), .p2_input(p2), .dsw_input(dips), .dsw2_input(16'hFFFF), .system_input(system),
        .main_rom_rdata(mdata), .main_rom_ready(mready), .main_rom_addr(ma), .main_rom_req(mreq),
        .cop_rom_rdata(cdata), .cop_rom_ready(cready), .cop_rom_addr(ca), .cop_rom_req(creq),
        .vblank_in(vblank), .ioctl_download(1'b0),
        .snd_addr(snd_addr), .snd_wr(snd_wr), .snd_rd(snd_rd), .snd_wdata(snd_wdata), .snd_rdata(snd_rdata),
        .text_vram_addr(11'd0), .spr_vram_addr(11'd0), .bg_vram_addr(11'd0), .fg_vram_addr(11'd0), .mg_vram_addr(11'd0), .pal_vram_addr(11'd0),
        .main_shared_rdata(16'hFFFF),
        .ss_workram(ss[0]), .ss_txt(ss[1]), .ss_scroll(ss[2]), .ss_bank(ss[3]), .ss_bg(ss[4]), .ss_fg(ss[5]), .ss_pal(ss[6]),
        .ss_spr(ss[7]), .ss_cpu(ss[8]), .ss_crtc(ss[9]), .ss_copa(ss[11]), .ss_copr(ss[15]), .ss_cpu_reload(1'b0));

    // The RAM as machine/seibucop.h's `ram` lays it out, but for the registers (0400 to 07FF)
    export "DPI-C" function peek;
    function int peek(input int at);
        int w;
        w = (at & 32'h1FFFF) >> 1;
        if (at >= 32'h400 && at < 32'h800) return 0;
        if (at >= 32'hC000 && at < 32'hD000) return {16'd0, u_main.u_spr_bus.spr_hi[w[10:0]], u_main.u_spr_bus.spr_lo[w[10:0]]};
        if (at >= 32'hD000 && at < 32'hD800) return {16'd0, u_main.bg_hi[{1'b0, w[9:0]}], u_main.bg_lo[{1'b0, w[9:0]}]};
        if (at >= 32'hD800 && at < 32'hE000) return {16'd0, u_main.fg_hi[{1'b0, w[9:0]}], u_main.fg_lo[{1'b0, w[9:0]}]};
        if (at >= 32'hE000 && at < 32'hE800) return {16'd0, u_main.mg_hi[{1'b0, w[9:0]}], u_main.mg_lo[{1'b0, w[9:0]}]};
        if (at >= 32'hE800 && at < 32'hF800) return {16'd0, u_main.txt_hi[w[10:0] - 11'h400], u_main.txt_lo[w[10:0] - 11'h400]};
        if (at >= 32'h1F000) return {16'd0, u_main.pal_hi[w[10:0]], u_main.pal_lo[w[10:0]]};
        return {16'd0, u_main.ram_hi[w[15:0]], u_main.ram_lo[w[15:0]]};
    endfunction
    export "DPI-C" function load;
    function void load(input int at, input int value);
        rom[at[19:0]] = value[15:0];
    endfunction

    assign ce = u_main.ce;
    assign stopped = u_main.cop_cpu_stall_w;
    assign picture = u_main.sprbuf_trig;
    assign rd = u_main.cpu_rd;
    assign wr = u_main.cpu_wr;
    assign code = u_main.u_cpu.code_fetch;
    assign addr = {u_main.cpu_addr[19:1], ~u_main.cpu_be[0]};
endmodule
