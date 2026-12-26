// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The two CPU boards and the shared RAM of rmonic79's Arcade-Raiden_MiSTer, as its Raiden.sv joins them, for a run in
// simulation (sim.cpp). Not here: the picture's side, and the Z80 (T80 is VHDL): the sound link is the harness's.
// The blank is the harness's too, so that both sides have it on the same clock. The ROMs answer in one clock.
module board (
    input  wire        clk,
    input  wire        reset,
    input  wire        vblank,
    input  wire  [7:0] p1, p2,
    input  wire [15:0] dips,
    output wire        snd_rd, snd_wr,
    output wire  [3:1] snd_addr,
    output wire [15:0] snd_wdata,
    input  wire [15:0] snd_rdata,
    output wire        m_message, s_message,
    output wire  [3:0] m_message_at, s_message_at,
    output wire [15:0] m_message_is, s_message_is,
    // (each CPU's bus as its board has it, for the trace)
    output wire        m_rd, m_wr, m_code, s_rd, s_wr, s_code,
    output wire [19:0] m_addr, s_addr,
    output wire        main_ce, sub_ce
);
    reg [15:0] main_rom [0:196607];
    reg [15:0] sub_rom [0:131071];

    ssbus_if ss[0:14]();
    genvar g;
    generate
        for (g = 0; g < 15; g = g + 1) begin : g_ss
            assign ss[g].data = 0;
            assign ss[g].addr = 0;
            assign ss[g].select = 8'hFF;
            assign ss[g].write = 0;
            assign ss[g].read = 0;
            assign ss[g].query = 0;
        end
    endgenerate

    wire [23:0] ma, sa;
    wire mreq, sreq;
    reg mready, sready;
    reg [15:0] mdata, sdata;
    always @(posedge clk) begin
        mready <= mreq & ~mready & ~reset;
        sready <= sreq & ~sready & ~reset;
        mdata <= main_rom[ma[18:1]];
        sdata <= sub_rom[sa[17:1]];
    end

    wire [11:1] m_at, s_at;
    wire m_cs, s_cs;
    wire [1:0] m_we, s_we;
    wire [15:0] m_w, s_w, m_r, s_r;
    raiden_shared_ram #(.SS_IDX(3)) u_shared (
        .clk(clk), .reset(reset),
        .main_addr(m_at), .main_cs(m_cs), .main_din(m_w), .main_dout(m_r), .main_we(m_we),
        .sub_addr(s_at), .sub_cs(s_cs), .sub_din(s_w), .sub_dout(s_r), .sub_we(s_we), .ss_shared(ss[3]));

    Raiden_main_top #(.SS_IDX_SPR(7), .SS_IDX_CPU(8)) u_main (
        .clk(clk), .reset(reset), .pause(1'b0), .board_raidenb(1'b0), .clk_sel(3'd0),
        .p1_input(p1), .p2_input(p2), .dsw_input(dips),
        .main_rom_rdata(mdata), .main_rom_ready(mready), .main_rom_addr(ma), .main_rom_req(mreq),
        .vblank_in(vblank), .ioctl_download(1'b0),
        .snd_addr(snd_addr), .snd_wr(snd_wr), .snd_rd(snd_rd), .snd_wdata(snd_wdata), .snd_rdata(snd_rdata),
        .text_vram_addr(11'd0), .spr_vram_addr(11'd0),
        .main_shared_addr(m_at), .main_shared_cs(m_cs), .main_shared_we(m_we), .main_shared_wdata(m_w), .main_shared_rdata(m_r),
        .ss_workram(ss[0]), .ss_txt(ss[1]), .ss_scroll(ss[2]), .ss_spr(ss[7]), .ss_cpu(ss[8]), .ss_cpu_reload(1'b0));

    Raiden_sub_top #(.SS_IDX_BG(4), .SS_IDX_FG(5), .SS_IDX_PAL(6), .SS_IDX_CPU(9), .SS_IDX_SUBRAM(11)) u_sub (
        .clk(clk), .reset(reset), .pause(1'b0), .clk_sel(3'd0),
        .sub_rom_rdata(sdata), .sub_rom_ready(sready), .sub_rom_addr(sa), .sub_rom_req(sreq),
        .vblank_in(vblank),
        .sub_shared_addr(s_at), .sub_shared_cs(s_cs), .sub_shared_we(s_we), .sub_shared_wdata(s_w), .sub_shared_rdata(s_r),
        .bg_vram_addr(11'd0), .fg_vram_addr(11'd0), .pal_vram_addr(11'd0),
        .ss_bg(ss[4]), .ss_fg(ss[5]), .ss_pal(ss[6]), .ss_cpu(ss[9]), .ss_cpu_reload(1'b0), .ss_subram(ss[11]));

    // The RAM as machine/seibuv30.h's `ram` lays it out, a word at a time (sim.cpp)
    export "DPI-C" function peek;
    function int peek(input int at);
        int w;
        w = (at & 32'hFFFF) >> 1;
        if (at < 32'h7000) return {16'd0, u_main.ram_hi[w[13:0]], u_main.ram_lo[w[13:0]]};
        if (at < 32'h8000) return {16'd0, u_main.u_spr_bus.spr_hi[w[10:0]], u_main.u_spr_bus.spr_lo[w[10:0]]};
        if (at < 32'h9000) return {16'd0, u_shared.mem_main_hi[w[10:0]], u_shared.mem_main_lo[w[10:0]]};
        if (at < 32'hA000) return 0;
        if (at < 32'hC000) return {16'd0, u_sub.ram_hi[w[11:0]], u_sub.ram_lo[w[11:0]]};
        if (at < 32'hC800) return {16'd0, u_sub.u_vbus.bg_hi[w[9:0]], u_sub.u_vbus.bg_lo[w[9:0]]};
        if (at < 32'hD000) return {16'd0, u_sub.u_vbus.fg_hi[w[9:0]], u_sub.u_vbus.fg_lo[w[9:0]]};
        if (at < 32'hE000) return {16'd0, u_sub.u_vbus.pal_hi[w[10:0]], u_sub.u_vbus.pal_lo[w[10:0]]};
        if (at < 32'hE800) return {16'd0, u_main.txt_hi[w[9:0]], u_main.txt_lo[w[9:0]]};
        if (at >= 32'hF000 && at < 32'hF040) return {16'd0, u_main.scroll_ram[w[4:0]]};
        return 0;
    endfunction
    // (a word of one of the two programs, before the reset is let go)
    export "DPI-C" function load;
    function void load(input int which, input int at, input int value);
        if (which == 0) main_rom[at[17:0]] = value[15:0];
        else sub_rom[at[16:0]] = value[15:0];
    endfunction

    // Every write to the shared RAM's first 16 bytes (the two CPUs' messages), for the times (sim.cpp)
    assign m_message = m_cs && m_we != 0 && m_at < 11'd8;
    assign s_message = s_cs && s_we != 0 && s_at < 11'd8;
    assign m_message_at = {1'b0, m_at[3:1]};
    assign s_message_at = {1'b0, s_at[3:1]};
    assign m_message_is = m_w;
    assign s_message_is = s_w;

    assign m_rd = u_main.cpu_rd;
    assign m_wr = u_main.cpu_wr;
    assign m_code = u_main.u_cpu.code_fetch;
    assign m_addr = {u_main.cpu_addr[19:1], ~u_main.cpu_be[0]};
    assign s_rd = u_sub.cpu_rd;
    assign s_wr = u_sub.cpu_wr;
    assign s_code = u_sub.u_cpu.code_fetch;
    assign s_addr = {u_sub.cpu_addr[19:1], ~u_sub.cpu_be[0]};
    assign main_ce = u_main.ce;
    assign sub_ce = u_sub.ce;
endmodule
