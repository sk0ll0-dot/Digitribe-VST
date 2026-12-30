// SPDX-License-Identifier: AGPL-3.0-or-later
// Digitribe 53 save slots. One preallocated file DT128S.DGT on the card holds
// 16 slots (one per pad). Each slot: 1 header sector (sounds, tempo, CRCs)
// plus the sequencer project blob (8 patterns x 16 parts).
// Safety rules:
//  * saves write only sectors inside DT128S.DGT; FAT and directories only in make94 (94);
//  * every written sector is read back and compared;
//  * the header (with the CRC of the data) is written last, so an interrupted
//    save shows the slot as damaged instead of loading half a project;
//  * saving and loading only while stopped.
#ifndef SAVE_SLOTS
#define SAVE_SLOTS 16
#endif
#ifndef SLOT_SECTORS
#define SLOT_SECTORS 520u
#endif
#ifndef SAVE_BYTES
#define SAVE_BYTES (SAVE_SLOTS * SLOT_SECTORS * 512u)
#endif
#define SAVE_RUNS 24

extern unsigned char *buffer(void);
extern unsigned encode(unsigned kind, uint32_t generation);
extern int valid(uint32_t n, unsigned kind);
extern int load(uint32_t n, unsigned kind);

enum { SV_IDLE, SV_WRITE, SV_HEAD, SV_READ };
static uint8_t save_hdr[512] __attribute__((section(".dtbank")));
static uint8_t save_fat[512] __attribute__((section(".dtbank")));
static uint32_t run_lba[SAVE_RUNS], run_len[SAVE_RUNS], runs, fat_cached = ~0u;
static uint8_t slot_state[SAVE_SLOTS];      // 0 empty, 1 used, 2 damaged
static uint8_t slot_tempo[SAVE_SLOTS], slot_engines[SAVE_SLOTS][16];
static uint16_t slot_gen[SAVE_SLOTS];
static unsigned sv_phase, sv_slot, sv_pos, sv_count, sv_sounds_only, save_ready, ask94;
static uint32_t sv_crc, sv_gen;

static uint32_t sv_fat_next(uint32_t c) {
    uint32_t l = fat + c / 128;
    if (!cluster_ok(c)) return 0;
    if (l != fat_cached) { if (!block_read(l, save_fat)) return 0; fat_cached = l; }
    return u32(save_fat + 4 * (c % 128)) & 0x0fffffffu;
}

// Cluster chain of DT128S.DGT as runs of consecutive sectors.
static int save_map(uint32_t c) {
    uint32_t need = SAVE_BYTES / 512u, have = 0, guard = 0;
    runs = 0; fat_cached = ~0u;
    while (have < need) {
        if (!cluster_ok(c) || ++guard > 0x100000u) return 0;
        uint32_t l = first(c);
        if (runs && run_lba[runs - 1] + run_len[runs - 1] == l) run_len[runs - 1] += spc;
        else { if (runs == SAVE_RUNS) return 0; run_lba[runs] = l; run_len[runs] = spc; runs++; }
        have += spc;
        if (have < need) c = sv_fat_next(c);
    }
    return 1;
}

// File sector k -> card LBA. 0 when outside the file.
static uint32_t save_lba(uint32_t k) {
    for (unsigned i = 0; i < runs; i++) { if (k < run_len[i]) return run_lba[i] + k; k -= run_len[i]; }
    return 0;
}

static unsigned wr_reason, wr_detail;   // 60 rev2: first failure of the last failed write
static int sec_try(uint32_t l, const uint8_t *p) {
    uint32_t r;
    if (!sd_cmd(0x2a18, l, &r, (uint8_t *)p) || (r & 0xfdffe008u)) return 0;
    for (unsigned i = 0;; i++) {
        if (i == 1024 || !sd_cmd(0x20d, rca, &r, 0) || (r & 0xfdffe008u)) return 0;
        if ((r & 0x1f00) == 0x900) break;
    }
    return block_read(l, sector) && !memcmp(sector, p, 512);
}
// Write one sector and read it back. 60 rev2: on failure try the other write methods; keep the one
// that works. 60 rev3: one try per method (4), and after each failure reset the controller, send
// CMD12 (the card leaves the receive state) and wait at most 16 status polls. Rev2 waited up to
// 1024 polls per try without resetting, and froze when the controller stopped answering.
__attribute__((noinline)) static int sec_put(uint32_t l, const uint8_t *p) {
    if (!l) return 0;
    unsigned m0 = wr_mode;
    for (unsigned t = 0; t < 4; t++) {
        wr_mode = (m0 + t) & 3;
        if (sec_try(l, p)) return 1;
        if (!t) { wr_reason = reason; wr_detail = detail; }
        uint32_t r;
        sd_reset(); sd_cmd(0x30c, 0, &r, 0);
        for (unsigned i = 0; i < 16; i++) {
            if (!sd_cmd(0x20d, rca, &r, 0)) { sd_reset(); continue; }
            if ((r & 0x1e00) == 0x800) break;
        }
    }
    wr_mode = m0;
    return 0;
}

// 60: say why a write failed (SD driver reason: 68 time, 69 card error, 70 no data ready).
static void save_done(const char *msg, unsigned ok);
static void hex2(char *out, unsigned v);
// "Wr fail r69 c24 s0025": driver reason, SD command, MMCST0 bits seen (first failed try)
static void save_fail(void) {
    static char m[24]; strcpy(m, "Wr fail r"); number(m + 9, wr_reason); strcat(m, " c"); number(m + strlen(m), wr_detail >> 24);
    strcat(m, " s"); unsigned n = strlen(m); hex2(m + n, wr_detail >> 8); hex2(m + n + 2, wr_detail); m[n + 4] = 0; save_done(m, 0);
}
static int save_put(uint32_t k, const uint8_t *p) {
    return k < SAVE_BYTES / 512u && sec_put(save_lba(k), p);
}

static int head_ok(const uint8_t *h) {
    return !memcmp(h, "DT53SAVE", 8) && crc32(h, 508) == u32(h + 508);
}

// Find the file, map it and read the 16 slot headers. Returns a message or 0.
__attribute__((noinline)) static const char *save_scan1(void) {
    save_ready = ask94 = 0;
    if (!card_init()) return "No SD card";
    find_files();
    if (!fs_ok) return "SD not readable (FAT32?)";
    if (!save_cluster) { ask94 = !dup94; return "No DT128S.DGT"; }
    if (!save_map(save_cluster)) return "DT128S fragmented";
    for (unsigned s = 0; s < SAVE_SLOTS; s++) {
        uint32_t l = save_lba(s * SLOT_SECTORS);
        if (!block_read(l, sector)) return "SD read error";
        slot_state[s] = head_ok(sector) ? 1 : !memcmp(sector, "DT53SAVE", 8) ? 2 : 0;
        slot_tempo[s] = sector[20];
        slot_gen[s] = u16(sector + 8);
        for (unsigned p = 0; p < 16; p++) slot_engines[s][p] = sector[22 + P_COUNT * p] % E_COUNT;
    }
    save_ready = 1;
    return 0;
}

// 59: one fresh card init before reporting an unreadable card.
static const char *save_scan(void) { const char *e = save_scan1(); return e && !fs_ok ? save_scan1() : e; }

static void put32(uint8_t *p, uint32_t v) { for (unsigned i = 0; i < 4; i++) p[i] = v >> (8 * i); }

// 94: make DT128S.DGT on the card, only after the user saw the warning and pressed SHIFT+WRITE.
// One contiguous run of free clusters. Write order: zeroed slot headers (free space), FAT chain in
// both copies, FSInfo free count "unknown", directory entry last. A stop before the entry only
// leaves lost clusters (a PC disk check frees them). Every write is read back.
__attribute__((noinline)) static const char *make94(void) {
    uint32_t need, c, start = 0, run = 0, l, end;
    const char *m = save_scan1();
    if (!ask94) return m ? m : "Save file ready";
    need = (SAVE_BYTES / 512u + spc - 1) / spc;   // 95: from the card scanned just now (card swap on the warning)
    if (dup94 || !dir94) return "Card: use a PC";
    fat_cached = ~0u;
    for (c = 2; c < clusters + 2 && run < need; c++) {
        l = fat + c / 128;
        if (l != fat_cached) { if (!block_read(l, save_fat)) return "SD read error"; fat_cached = l; }
        if (u32(save_fat + 4 * (c % 128)) & 0x0fffffffu) run = 0; else if (!run++) start = c;
    }
    fat_cached = ~0u;
    if (run < need) return "No room: use a PC";
    end = start + need;
    memset(save_hdr, 0, 512);
    for (c = 0; c < SAVE_SLOTS; c++) if (!sec_put(first(start) + c * SLOT_SECTORS, save_hdr)) return "Write failed";
    for (c = start; c < end;) {
        l = fat + c / 128;
        if (!block_read(l, save_fat)) return "SD read error";
        do { uint8_t *e = save_fat + 4 * (c % 128); put32(e, (u32(e) & 0xf0000000u) | (c + 1 == end ? 0x0fffffffu : c + 1)); } while (++c < end && c % 128);
        if (!sec_put(l, save_fat) || (mirror91 && !sec_put(l + mirror91, save_fat))) return "Write failed: PC fix";
    }
    if (block_read(fsi94, save_fat) && u32(save_fat) == 0x41615252u && u32(save_fat + 484) == 0x61417272u) {
        put32(save_fat + 488, ~0u); sec_put(fsi94, save_fat);
    }
    if (!block_read(dir94, save_hdr) || save_hdr[off94]) return "Write failed: PC fix";
    uint8_t *e = save_hdr + off94;
    memset(e, 0, 32);
    memcpy(e, "DT128S  DGT\x20", 12);
    e[16] = e[18] = e[24] = 0x94; e[17] = e[19] = e[25] = 0x5d;   // 2026-12-20
    e[20] = start >> 16; e[21] = start >> 24; e[26] = start; e[27] = start >> 8; put32(e + 28, SAVE_BYTES);
    if (!sec_put(dir94, save_hdr)) return "Write failed: PC fix";
    m = save_scan1();
    return m ? m : "Save file ready";
}

// Start a save of the current project and sounds into slot s.
static const char *save_begin(unsigned s) {
    if (running || recording) return "Stop first";
    if (!save_ready || s >= SAVE_SLOTS) return "Card not ready";
    sv_gen = 0;
    for (unsigned i = 0; i < SAVE_SLOTS; i++) if (slot_state[i] == 1 && slot_gen[i] >= sv_gen) sv_gen = slot_gen[i] + 1u;
    sv_count = encode(0, sv_gen);
    if (!sv_count) return "Project invalid";
    sv_crc = crc32(buffer(), sv_count);
    memset(save_hdr, 0, 512);
    memcpy(save_hdr, "DT53SAVE", 8);
    put32(save_hdr + 8, sv_gen); put32(save_hdr + 12, sv_count); put32(save_hdr + 16, sv_crc);
    save_hdr[20] = tempo;
    memcpy(save_hdr + 22, pp, sizeof pp);
    save_hdr[300] = 'F';                     // 56: FX slots + master wet (older saves: zeros here)
    for (unsigned s = 0; s < 3; s++) { save_hdr[301 + 2 * s] = fx_slot[s] & 255; save_hdr[302 + 2 * s] = fx_slot[s] >> 8; }
    save_hdr[307] = mfx_mix;
    memcpy(save_hdr + 310, lfo, sizeof lfo);  // 56: 16 x {dest, rate, depth, wave}
    memcpy(save_hdr+374,"FX62",4);
    memcpy(save_hdr+378,busv,8);
    save_hdr[386]=duck_amt; save_hdr[387]=master_on;
    store63(save_hdr);
    put32(save_hdr + 508, crc32(save_hdr, 508));
    sv_slot = s; sv_pos = 0; sv_phase = SV_WRITE;
    return 0;
}

static const char *load_begin(unsigned s, unsigned sounds_only) {
    if (running || recording) return "Stop first";
    if (!save_ready || s >= SAVE_SLOTS) return "Card not ready";
    if (slot_state[s] != 1) return slot_state[s] ? "Slot damaged" : "Slot empty";
    if (!block_read(save_lba(s * SLOT_SECTORS), save_hdr)) {record62(11,s+1,1,reason);return "SD read error";}
    if (!head_ok(save_hdr)) {record62(11,s+1,2,0);return "Slot damaged";}
    sv_count = u32(save_hdr + 12);
    if (sv_count != 516u * 512u) {record62(11,s+1,3,0);return "Slot damaged";}
    sv_slot = s; sv_pos = 0; sv_sounds_only = sounds_only; sv_phase = SV_READ;
    return 0;
}

static void sound_apply(void);
static void save_done(const char *msg, unsigned ok);

// Called from app_run: four sectors per pass, so the panel stays responsive.
static void save_pump(void) {
    uint8_t *b = buffer();
    unsigned n = (sv_count + 511) / 512;
    if (!sv_phase) return;
    for (unsigned k = 0; k < 4 && sv_phase; k++) {
        if (sv_phase == SV_WRITE) {
            if (sv_pos == n) { sv_phase = SV_HEAD; continue; }
            if (!save_put(sv_slot * SLOT_SECTORS + 1 + sv_pos, b + 512 * sv_pos)) { save_fail(); return; }
            sv_pos++;
        } else if (sv_phase == SV_HEAD) {
            if (!save_put(sv_slot * SLOT_SECTORS, save_hdr)) { save_fail(); return; }
            slot_state[sv_slot] = 1; slot_gen[sv_slot] = sv_gen; slot_tempo[sv_slot] = tempo;
            for (unsigned p = 0; p < 16; p++) slot_engines[sv_slot][p] = pp[p][P_ENGINE];
            save_done(wr_mode ? (wr_mode == 1 ? "Saved + checked w1" : wr_mode == 2 ? "Saved + checked w2" : "Saved + checked w3") : "Saved + checked", 1);
        } else if (sv_phase == SV_READ) {
            if (sv_sounds_only || sv_pos == n) {
                unsigned fault=sv_sounds_only?0:crc32(b,sv_count)!=u32(save_hdr+16)?4:!valid(sv_count,0)?5:!load(sv_count,0)?6:0;
                if(fault){
                    record62(11,sv_slot+1,fault,0);
                    save_done("Slot damaged", 0); return;
                }
                if (!sv_sounds_only) tempo = save_hdr[20] < 80 ? 174 : save_hdr[20];
                memcpy(pp, save_hdr + 22, sizeof pp);
                for (unsigned s = 0; s < 3; s++) fx_slot[s] = save_hdr[300] == 'F' ? save_hdr[301 + 2 * s] | save_hdr[302 + 2 * s] << 8 : 0xffff;
                mfx_mix = save_hdr[300] == 'F' ? save_hdr[307] : 128;
                for (unsigned q = 0; q < 16; q++) for (unsigned f = 0; f < 4; f++) {
                    unsigned x = save_hdr[300] == 'F' ? save_hdr[310 + 4 * q + f] : lfo_default[f];
                    lfo[q][f] = f == LF_DEST ? (x < LFO_DESTS ? x : 0) : f == LF_WAVE ? (x < LFO_WAVES ? x : 0) : x;
                }
                restore63(save_hdr);
                sound_apply();
                if(!sv_sounds_only && !memcmp(save_hdr+374,"FX62",4)){
                    for(unsigned i=0;i<8;i++)bus_set(i,save_hdr[378+i]);
                    duck_amt=save_hdr[386]>240?240:save_hdr[386];
                    ft_set_module_param(0,V51_MASTER,(6u<<16)|duck_amt);
                    master50(save_hdr[387]);
                }
                save_done(sv_sounds_only ? "Sounds loaded" : "Loaded", 1);
                return;
            }
            if (!block_read(save_lba(sv_slot * SLOT_SECTORS + 1 + sv_pos), b + 512 * sv_pos)) { record62(11,sv_slot+1,7,reason); save_done("SD read error", 0); return; }
            sv_pos++;
        }
    }
}
