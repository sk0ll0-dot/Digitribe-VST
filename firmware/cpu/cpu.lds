/*
 * Linker script for Freetribe.
 */

OUTPUT_FORMAT("elf32-littlearm", "elf32-littlearm", "elf32-littlearm")
OUTPUT_ARCH(arm)

HEAP_SIZE = 8; /* init.S clears at least one aligned word. */
ASSERT(!DEFINED(malloc) && !DEFINED(calloc) && !DEFINED(realloc) && !DEFINED(_malloc_r), "Dynamic allocator needs a heap")
STACK_SIZE = 0x1f80;
VECTOR_TABLE_SIZE = 0x80;

MEMORY
{
    OC_RAM (rwx)    : ORIGIN = 0x80000000, LENGTH = 0x1ffc0
    BANK (rw) : ORIGIN = 0xc1000000, LENGTH = 1024K
    ARM_RAM (rwx)   : ORIGIN = 0xFFFF0000, LENGTH = 0x2000
}

SECTIONS
{
    . = 0x80000000;
	. = ALIGN(4);

    .rsthand :
    {
        *init.S.o    (.text)
    } > OC_RAM
 
	. = ALIGN(4);
	.text :
	{
        *monosynth.c.o(.text.menu_value*)
	    *(.text)
        *usb23.c.o(.text.dt_usb_poll .rodata*)
        *(EXCLUDE_FILE(*monosynth.c.o) .rodata.str1.1 EXCLUDE_FILE(*monosynth.c.o) .rodata.str1.4 EXCLUDE_FILE(*monosynth.c.o) .rodata)
	} > OC_RAM

	. = ALIGN(4);

	.data :
	{
	    *(.data)
	} > OC_RAM
	
	. = ALIGN(4);

	_bss_start = .;
	.bss :
	{
	    *(.bss)
        *(.bss.mcu_tx_rbmem)
        *dev_*.o(.bss.*) *svc_*.o(.bss.*) *ring_buffer.c.o(.bss.*)
	} > OC_RAM

    .bank (NOLOAD) : {
        _bank_begin = .;
        *native.o(.bss .bss.*)
        *(.bss.project .bss.g_exp_buffer .bss.g_mempool)
        *(.dtbank)
        *monosynth.c.o(.bss.sector .bss.slot_engines .bss.run_lba .bss.run_len .bss.ext_lba .bss.ext_len .bss.up_lba .bss.up_len .bss.sectors83 .bss.checks83 .bss.pcm_sector .bss.pcm_crc .bss.slot_gen .bss.locations .bss.slot_state .bss.slot_tempo .bss.pp .bss.led_want .bss.led_sent .bss.lfo .bss.btn_fn)
        . = ALIGN(4);
        _bank_end = .;
    } > BANK
    /* 56: remaining zero data goes before the 16 KB-aligned MMU table (fills the gap) */
    .dt_rest (NOLOAD) : { *(EXCLUDE_FILE(*native.o *startup.c.o) .bss.*) *startup.c.o(EXCLUDE_FILE(*native.o) .bss.[!p]*) } > OC_RAM
    .dt_mmu (NOLOAD) : { *(.bss.page_table) } > OC_RAM
    ASSERT(ADDR(.dt_mmu) == 0x80010000, "MMU table moved")
    . = ALIGN(8);
	_bss_end = .;    /* 56 fix: the zeroing at boot ends here, BEFORE the loaded tables below */
    .late_art : { *(.late_art) *monosynth.c.o(.rodata .rodata.*) } > OC_RAM   /* 56: app tables and strings after the 16 KB-aligned MMU table; loaded data, never zeroed */
	
	.heap ALIGN(8) :
	{
        _heap_start = .;

	     . += HEAP_SIZE;

        _heap_end = .;
	} > OC_RAM

    /*
     * Vector table is moved to 
     * ARM RAM by startup code.
     */
    .logger : { *native.o(.text.*75* .text.valid .text.*73 .text.*66 .text.*68 .text.tick .text.native_step) *monosynth.c.o(.text.*81* .text.*93* .text.editor80* .text.*97 .text.menu* .text.*66* .text.*68* .text.*69* .text.*70* .text.*74* .text.*75* .text.*73* .text.*72* .text._encoder_callback* .text.*67*)  *monosynth.c.o(.text._knob_callback .text.app_init .text.logs62 .text.error62* .text.record62* .text.paint_home* .text.paint_save* .text.button_function* .text.backup62 .text.import_pcm .text.save_pump* .text.save_done .text.save_fail) *diag.c.o(.text* .rodata*) KEEP(*link.c.o(.text* .rodata*)) *ring_buffer.c.o(.text*) *svc_dsp.c.o(.text*) *gui_task.c.o(.text*) *midi_fsm.c.o(.text*) *svc_panel.c.o(.text*) } > OC_RAM   /* 59/60: code moved here to keep the area before the MMU table small */
    ASSERT(. <= 0x8001ffc0, "Boot handoff overlap")
	.vector_table :
	{
        . = ALIGN(8); 
        _vector_table = .;


	    . += VECTOR_TABLE_SIZE; 

	} > ARM_RAM

    /*
     * Put the stack in ARM RAM for now.
     * This is VERY BAD as it grows 
     * toward the vector table.
     *
     * Once the app is compiled standalone
     * and loaded into external DDR,
     * the stack goes back in On-Chip RAM
     * and we use ARM RAM for interrupt handling.
     */
	.stack :
	{
        . = ALIGN(8); 
        _stack_low = .;


	     . += STACK_SIZE; 

        _stack = .;
	} > ARM_RAM

}
