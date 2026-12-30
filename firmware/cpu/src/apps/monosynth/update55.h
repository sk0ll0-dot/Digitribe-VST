// SPDX-License-Identifier: AGPL-3.0-or-later
// Digitribe 55 app update over USB-MIDI or DIN SysEx.
// DGTAPP.BIN holds two 128 KB slots (A/B). The selector boots the newest valid
// one, so an update always writes the slot that is NOT running:
//   BEGIN size crc -> DATA blocks of 256 bytes, in order -> COMMIT.
// COMMIT checks the CRC of the staged body, then the pump writes the target
// slot: header sector zeroed first, body sectors, header last. Every sector is
// read back. A cut-off update leaves the running slot untouched and the target
// slot invalid, so the next boot still runs the current app.
// Only sectors inside DGTAPP.BIN are written; FAT and directories never.
// 60: DGTEXT.BIN (two 128 KB slots, "DGX1" header + packed DSP loader) goes with it:
//   BEGIN size crc xsize xcrc -> blocks of the app, then of the DSP image -> COMMIT.
// The image is written first, into the DGTEXT slot the running app does not use,
// then the app slot as before (its header last). The app at boot takes the
// DGTEXT slot whose payload matches the length and CRC it was built with.
#define UPD_STAGE ((uint8_t *)0xC1100000u)   // DDR, outside BANK (0xC1000000 + 512K)
#define UPD_SLOT 131072u
#define UPD_RUNS 24   // 59: was 8; a file copied by Windows can be in more pieces
#define UPD_XSTAGE ((uint8_t *)0xC1120000u)  // 60: DSP image stage (header + payload)
enum { UP_IDLE, UP_RECV, UP_ZERO, UP_BODY, UP_HEAD, UP_DONE, UP_FAIL, UP_XZERO, UP_XBODY, UP_XHEAD };
#define UP_WRITING(p) (((p) >= UP_ZERO && (p) <= UP_HEAD) || (p) >= UP_XZERO)
enum { UE_OK, UE_BUSY, UE_CARD, UE_SIZE, UE_BLOCK, UE_CRC, UE_WRITE, UE_STATE, UE_VECTOR };
static unsigned up_phase, up_err, up_target, up_next, up_blocks, up_size, up_pos;
static uint32_t up_why;   // 59: which card step failed (reported in v1 with UE_CARD)
static uint32_t up_crc, up_gen, up_lba[UPD_RUNS], up_len[UPD_RUNS], up_runs;
static uint32_t ext_lba[UPD_RUNS], ext_len[UPD_RUNS], ext_runs, up_xsize, up_xcrc, up_ablocks;
static unsigned ext_slot = 255, up_xtarget;   // 60: DGTEXT slot used at boot / written by the update
extern const unsigned dt_ext_len, dt_ext_crc;

static uint32_t run_sector(const uint32_t *lba, const uint32_t *len, uint32_t runs, uint32_t k) {   // file sector -> LBA, 0 outside
    for (unsigned i = 0; i < runs; i++) { if (k < len[i]) return lba[i] + k; k -= len[i]; }
    return 0;
}
static uint32_t up_sector(uint32_t k) { return run_sector(up_lba, up_len, up_runs, k); }
static uint32_t ext_sector(uint32_t k) { return run_sector(ext_lba, ext_len, ext_runs, k); }

// Map a 256 KB file's cluster chain as runs of sectors. 0 = ok, 5 broken chain, 6 too many pieces.
static uint32_t map_runs(uint32_t c, uint32_t *lba, uint32_t *len, uint32_t *runs) {
    uint32_t have = 0, guard = 0;
    *runs = 0;
    while (have < 2 * UPD_SLOT / 512) {
        if (!cluster_ok(c) || ++guard > 4096) return 5;
        uint32_t l = first(c);
        if (*runs && lba[*runs - 1] + len[*runs - 1] == l) len[*runs - 1] += spc;
        else { if (*runs == UPD_RUNS) return 6; lba[*runs] = l; len[*runs] = spc; ++*runs; }
        have += spc;
        uint32_t next=fat_next(c);
        if(mirror91 && (!block_read(fat+mirror91+c/128,sector) ||
            (u32(sector+4*(c%128))&0x0fffffffu)!=next))return 5;
        c=next;
    }
    return c<0xffffff8u?5:0;
}

static uint32_t le32(const uint8_t *p);
unsigned usb_booted;   // 91r2: 1 = DSP image came from the USB boot mailbox
// 60: at DSP boot. Card -> DGTEXT.BIN slot matching this build -> dst (DDR). 1 = ok.
unsigned dt_ext_boot(uint8_t *dst) {
    // 91r2: USB boot (no card). The USB stage leaves the DGX1 block in a DDR mailbox:
    // 'DGUB', length, crc, ~crc, then header + packed DSP. Used once, only if every check holds.
    volatile uint32_t *mb = (volatile uint32_t *)0xC1400000u;
    if (mb[0] == 0x42554744u) {
        const uint8_t *m = (const uint8_t *)0xC1400010u;
        uint32_t n = mb[1], c = mb[2];
        mb[0] = 0;
        if (n == 512 + dt_ext_len && mb[3] == ~c && crc32(m, n) == c && le32(m) == 0x31584744u &&
            le32(m + 4) == dt_ext_len && le32(m + 8) == dt_ext_crc && le32(m + 12) == ~dt_ext_crc) {
            memcpy(dst, m + 512, dt_ext_len);
            if (crc32(dst, dt_ext_len) == dt_ext_crc) { usb_booted = 1; return 1; }
        }
    }
    if (!card_init()) return 0;
    find_files();
    if (!ext_cluster || ext_bytes != 2 * UPD_SLOT || map_runs(ext_cluster, ext_lba, ext_len, &ext_runs)) return 0;
    for (unsigned s = 0; s < 2; s++) {
        uint32_t base = s * 256u, l = ext_sector(base), n = (dt_ext_len + 511) / 512, k;
        if (!l || !block_read(l, sector) || le32(sector) != 0x31584744u || le32(sector + 4) != dt_ext_len ||
            le32(sector + 8) != dt_ext_crc || le32(sector + 12) != ~dt_ext_crc) continue;
        for (k = 0; k < n; k++) if (!(l = ext_sector(base + 1 + k)) || !block_read(l, dst + 512 * k)) break;
        if (k == n && crc32(dst, dt_ext_len) == dt_ext_crc) { ext_slot = s; return 1; }
    }
    return 0;
}

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// The packer fills this word with the CRC of the image with this word zeroed.
// Corruption check only. Publisher authentication is handled by Studio.
static const uint32_t self91 __attribute__((section(".late_art"))) = 0;
static int __attribute__((noinline,section(".text.check91_81"))) pair91(void){
    // Both chains end at EOC, so any shared cluster implies a shared tail.
    if(up_sector(511)==ext_sector(511))return 0;
    uint32_t gen[2],used=0;
    for(unsigned s=0;s<2;s++){
        if(!block_read(up_sector(256*s),sector))return 0;
        gen[s]=u32(sector+20);
        unsigned i=0;
        while(i<512&&!sector[i])i++;
        if(i==512)continue;
        if(u32(sector)!=0x31544744u)return 0;
        used|=1u<<s;
    }
    uint32_t diff=gen[1]-gen[0];
    if(!used||(used==3&&!(diff<<1)))return 0;
    unsigned src=used==2||(used==3&&(int32_t)diff>0);
    uint8_t *h=(uint8_t *)0xC1140000u,*a=h+512;
    for(unsigned i=0;i<256;i++)
        if(!block_read(up_sector(256*src+i),h+i*512))return 0;
    unsigned n=u32(h+8),c=u32(h+12),off=(uintptr_t)&self91-0x80000000u;
    if(u32(h)!=0x31544744u||u32(h+4)!=0x80000000u||n>130560||(n&3)||
       n<off+4||u32(h+16)!=~c||u32(h+20)!=gen[src]||crc32(a,n)!=c)return 0;
    for(unsigned i=24;i<512;i++)if(h[i])return 0;
    for(unsigned i=n;i<130560;i++)if(a[i])return 0;
    *(uint32_t*)(a+off)=0;
    if(crc32(a,n)!=*(const volatile uint32_t*)&self91)return 0;
    up_target=src^1;
    up_gen=gen[src]+1;
    return 1;
}

// Reuse the DSP boot scratch only after startup. Never touch incoming blocks.
static int verify91(void){
    unsigned old=ext_slot;
    int ok=dt_ext_boot((uint8_t *)0xC1140000u)&&old==ext_slot&&fs_ok&&
        app_bytes==2*UPD_SLOT&&!map_runs(app_cluster,up_lba,up_len,&up_runs)&&pair91();
    ext_slot=old;
    return ok;
}

static unsigned up_begin(uint32_t size, uint32_t crc, uint32_t xsize, uint32_t xcrc) {
    if(ext_slot>1||!xsize||up_phase==UP_DONE)return UE_STATE;
    if (running || recording || phase_io || sv_phase || UP_WRITING(up_phase)) return UE_BUSY;
    if (size < 256 || size > 130560 || (size & 3) || xsize > 130560) return UE_SIZE;
    up_phase = UP_IDLE;
    up_why = 0;
    if(!verify91()){up_why=8;return UE_CARD;}
    memset(UPD_STAGE, 0, 2 * UPD_SLOT);   // app stage and DSP image stage
    up_xtarget = ext_slot < 2 ? ext_slot ^ 1 : up_target;
    up_size = size; up_crc = crc; up_next = 0; up_ablocks = (size + 255) / 256;
    up_xsize = xsize; up_xcrc = xcrc; up_blocks = up_ablocks + (xsize + 255) / 256;
    up_phase = UP_RECV; up_err = UE_OK;
    return UE_OK;
}

// q: 7-bit block index (2 bytes), 293 bytes Korg 7-in-8, 7-bit checksum.
static unsigned up_data(const uint8_t *q) {
    if (up_phase != UP_RECV) return UE_STATE;
    unsigned idx = q[0] | q[1] << 7, sum = 0;
    for (unsigned i = 0; i < 295; i++) sum += q[i];
    if ((sum & 127) != q[295]) return UE_BLOCK;
    if (idx + 1 == up_next) return UE_OK;                 // repeat of the last block: already have it
    if (idx != up_next || idx >= up_blocks) return UE_BLOCK;
    unsigned j = idx < up_ablocks ? idx : idx - up_ablocks, lim = idx < up_ablocks ? up_size : up_xsize;
    uint8_t *d = (idx < up_ablocks ? UPD_STAGE : UPD_XSTAGE) + 512 + 256 * j;
    const uint8_t *s = q + 2;
    for (unsigned o = 0; o < 256; s += 8) {
        for (unsigned i = 0; i < 7 && o < 256; i++, o++) {
            uint8_t v = s[i + 1] | ((s[0] >> i) & 1) << 7;
            if (256 * j + o < lim) d[o] = v;
        }
    }
    up_next++;
    return UE_OK;
}

static unsigned up_commit(void) {
    if (up_phase != UP_RECV || up_next != up_blocks) return UE_STATE;
    if (running || recording || phase_io || sv_phase) return UE_BUSY;
    uint8_t *h = UPD_STAGE;
    if (crc32(h + 512, up_size) != up_crc) { up_phase = UP_FAIL; return up_err = UE_CRC; }
    if (le32(h + 512) != 0xe59f009cu) { up_phase = UP_FAIL; return up_err = UE_VECTOR; }
    if (up_xsize && crc32(UPD_XSTAGE + 512, up_xsize) != up_xcrc) { up_phase = UP_FAIL; return up_err = UE_CRC; }
    unsigned target=up_target,gen=up_gen;
    if(!verify91()||target!=up_target||gen!=up_gen){
        up_phase=UP_FAIL;up_why=8;return up_err=UE_CARD;
    }
    memcpy(UPD_XSTAGE, "DGX1", 4); put32(UPD_XSTAGE + 4, up_xsize); put32(UPD_XSTAGE + 8, up_xcrc); put32(UPD_XSTAGE + 12, ~up_xcrc);
    memcpy(h, "DGT1", 4); put32(h + 4, 0x80000000u); put32(h + 8, up_size);
    put32(h + 12, up_crc); put32(h + 16, ~up_crc); put32(h + 20, up_gen);
    up_pos = 0; up_phase = up_xsize ? UP_XZERO : UP_ZERO;
    gui_post("Updating app...");
    return UE_OK;
}

// From app_run: four sectors per pass, never while playing.
static void update_pump(void) {
    if (!UP_WRITING(up_phase) || running || recording) return;
    uint32_t base = up_target * 256u, xb = up_xtarget * 256u;
    for (unsigned k = 0; k < 4 && UP_WRITING(up_phase); k++) {
        int ok;
        if (up_phase == UP_XZERO) { memset(save_hdr, 0, 512); ok = sec_put(ext_sector(xb), save_hdr); up_phase = UP_XBODY; up_pos = 1; }
        else if (up_phase == UP_XBODY) { ok = sec_put(ext_sector(xb + up_pos), UPD_XSTAGE + 512 * up_pos); if (++up_pos > (up_xsize + 511) / 512) up_phase = UP_XHEAD; }
        else if (up_phase == UP_XHEAD) { ok = sec_put(ext_sector(xb), UPD_XSTAGE); up_phase = UP_ZERO; }
        else if (up_phase == UP_ZERO) { memset(save_hdr, 0, 512); ok = sec_put(up_sector(base), save_hdr); up_phase = UP_BODY; up_pos = 1; }
        else if (up_phase == UP_BODY) { ok = sec_put(up_sector(base + up_pos), UPD_STAGE + 512 * up_pos); if (++up_pos == 256) up_phase = UP_HEAD; }
        else { ok = sec_put(up_sector(base), UPD_STAGE); up_phase = UP_DONE; }
        if (!ok) { up_phase = UP_FAIL; up_err = UE_WRITE; up_why = wr_reason << 24 | (wr_detail & 0xffff) << 8 | (up_pos & 255);   // 60: why
                   gui_post("Update write failed"); gui_dirty = 1; return; }
    }
    if (up_phase == UP_DONE) { gui_post(up_target ? "Updated B, restart" : "Updated A, restart"); gui_dirty = 1; }
}

// SysEx command 8..12 for link.c. r: 21-byte reply already holding the common fields.
void update_reply(const uint8_t *q, unsigned n, uint8_t *r) {
    unsigned cmd = q[4], e = UE_STATE, v1, v2;
    if (cmd == 8 && n == 16) {
        uint32_t size = 0, crc = 0;
        for (unsigned i = 0; i < 5; i++) { size |= (uint32_t)q[5 + i] << (7 * i); crc |= (uint32_t)q[10 + i] << (7 * i); }
        e = up_begin(size, crc, 0, 0);
    } else if (cmd == 8 && n == 26) {   // 60: with the DSP image
        uint32_t v[4] = {0};
        for (unsigned k = 0; k < 4; k++) for (unsigned i = 0; i < 5; i++) v[k] |= (uint32_t)q[5 + 5 * k + i] << (7 * i);
        e = up_begin(v[0], v[1], v[2], v[3]);
    } else if (cmd == 9 && n == 302) e = up_data(q + 5);
    else if (cmd == 10 && n == 6) e = up_commit();
    else if (cmd == 11 && n == 6) e = up_phase == UP_FAIL ? up_err : UE_OK;
    else if (cmd == 12 && n == 6) { if (!UP_WRITING(up_phase) && up_phase!=UP_DONE) up_phase = UP_IDLE; e = UE_OK; }
    v1 = e == UE_CARD || e == UE_WRITE ? up_why : up_phase == UP_RECV ? up_next : up_pos;
    v2 = cmd==11 ? (0x5100u | ((loaded62&7)<<5) | (PULSE90<<4) | (use83<<3) | (ext_slot&3)) : up_target | (up_gen << 1);
    r[4] = 68; r[8] = e; r[9] = up_phase;
    for (unsigned i = 0; i < 5; i++) { r[10 + i] = (v1 >> (7 * i)) & 127; r[15 + i] = (v2 >> (7 * i)) & 127; }
}

// The kit starts on a sector boundary in the verified, active DGX1 slot.
// Keep the DSP prefix identical. Reuse the normal loader for all PCM reads.
#if PULSE90
static int pulse90(void){
 if(ext_slot>1||dt_ext_len!=KIT_OFFSET90+33*512)return 0;
 if(!ext_cluster||ext_bytes!=2*UPD_SLOT||map_runs(ext_cluster,ext_lba,ext_len,&ext_runs))return 0;
 unsigned base=256*ext_slot+1+KIT_OFFSET90/512;
 unsigned l=ext_sector(base);
 if(!l||!block_read(l,sector)||memcmp(sector,"DTKIT083",8)||
    crc32(sector,136)!=KIT_HEADER90||u32(sector+136)!=KIT_HEADER90)return 0;
 for(unsigned i=0;i<32;i++)checks83[i]=u32(sector+8+i*4);
 for(unsigned i=0;i<32;i++){
   l=ext_sector(base+1+i);
   if(!l||!block_read(l,sector)||crc32(sector,512)!=checks83[i])return 0;
   sectors83[i]=l;
 }
 return 1;
}
#endif
