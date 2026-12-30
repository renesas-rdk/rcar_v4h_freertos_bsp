SEARCH_DIR(.)

INCLUDE lscript_common.ld

/* These values may need changing depending on your app */
_IRQ_STACK_SIZE    = 0x57800;    /* 350 KB */
_FIQ_STACK_SIZE    = 0x2800;     /* 10 KB  */
_SVC_STACK_SIZE    = 0x2800;     /* 10 KB  */
_ABORT_STACK_SIZE  = 0x2800;     /* 10 KB  */
_UNDEF_STACK_SIZE  = 0x2800;     /* 10 KB  */
_SYS_STACK_SIZE    = 0x2800;     /* 10 KB  */
_HYP_STACK_SIZE    = 0x2800;     /* 10 KB  */
PROVIDE(_HEAP_SIZE = 0x100000);  /* 1 MB */
_TCM_SIZE          = 0x8000;     /* 32 KB - TODO: Need to review */
/* Heap uses HeapBase global var, see configTOTAL_HEAP_SIZE */

/* Address of RAM */
_RAM_START = ORIGIN(rt-vram1_base_addr);
_RAM_SIZE = LENGTH(rt-vram1_base_addr);

SECTIONS
{
.text (READONLY): {
   __kernel_region_start__ = .;
   _vector_table = .;
   *(.isr_vector)
   *(.vectors)
   *(.boot)
   *(.text)
   *(.text.*)
   *(.rawpcm)
   *(.gnu.linkonce.t.*)
   *(.plt)
   *(.gnu_warning)
   *(.gcc_except_table)
   *(.glue_7)
   *(.glue_7t)
   *(.ARM.extab)
   *(.gnu.linkonce.armextab.*)
   KEEP (*(.init))
   KEEP (*(.fini))
   __kernel_region_end__ = .;

   . = ALIGN(_TCM_SIZE);
   __tcm_start__ = .;
   *(.tcm.code)
   *(.tcm.*)
   ASSERT(. <= __tcm_start__ + _TCM_SIZE, "ERROR: .tcm.* are exceeded _TCM_SIZE");
   . = __tcm_start__ + _TCM_SIZE;
   __tcm_end__ = .;

} > rt-vram1_base_addr

.preinit_array (READONLY): {
   __preinit_array_start = .;
   KEEP (*(SORT(.preinit_array.*)))
   KEEP (*(.preinit_array))
   __preinit_array_end = .;
} > rt-vram1_base_addr

.init_array (READONLY): {
   __init_array_start = .;
   KEEP (*(SORT(.init_array.*)))
   KEEP (*(.init_array))
   __init_array_end = .;
} > rt-vram1_base_addr


.fini_array (READONLY): {
   __fini_array_start = .;
   KEEP (*(SORT(.fini_array.*)))
   KEEP (*(.fini_array))
   __fini_array_end = .;
} > rt-vram1_base_addr

.interp : {
   KEEP (*(.interp))
} > rt-vram1_base_addr

.rodata : {
   __rodata_start = .;
   *(.rodata)
   *(.rodata.*)
   *(.gnu.linkonce.r.*)
   __rodata_end = .;
} > rt-vram1_base_addr

.rodata1 : {
   __rodata1_start = .;
   *(.rodata1)
   *(.rodata1.*)
   __rodata1_end = .;
   . = ALIGN(64);
   __ro_region_end__ = .;
} > rt-vram1_base_addr

.data : {
   __data_start = .;
   *(.data)
   *(.data.*)
   *(.gnu.linkonce.d.*)
   *(.jcr)
   *(.got)
   *(.got.plt)
   __data_end = .;
} > rt-vram1_base_addr

.data1 : {
   __data1_start = .;
   *(.data1)
   *(.data1.*)
   __data1_end = .;
} > rt-vram1_base_addr

.ctors : {
   __CTOR_LIST__ = .;
   ___CTORS_LIST___ = .;
   KEEP (*crtbegin.o(.ctors))
   KEEP (*(EXCLUDE_FILE(*crtend.o) .ctors))
   KEEP (*(SORT(.ctors.*)))
   KEEP (*(.ctors))
   __CTOR_END__ = .;
   ___CTORS_END___ = .;
} > rt-vram1_base_addr

.dtors : {
   __DTOR_LIST__ = .;
   ___DTORS_LIST___ = .;
   KEEP (*crtbegin.o(.dtors))
   KEEP (*(EXCLUDE_FILE(*crtend.o) .dtors))
   KEEP (*(SORT(.dtors.*)))
   KEEP (*(.dtors))
   __DTOR_END__ = .;
   ___DTORS_END___ = .;
} > rt-vram1_base_addr

.fixup : {
   __fixup_start = .;
   *(.fixup)
   __fixup_end = .;
} > rt-vram1_base_addr

.eh_frame : {
   *(.eh_frame)
} > rt-vram1_base_addr

.eh_framehdr : {
   __eh_framehdr_start = .;
   *(.eh_framehdr)
   __eh_framehdr_end = .;
} > rt-vram1_base_addr

.gcc_except_table : {
   *(.gcc_except_table)
} > rt-vram1_base_addr


.ARM.exidx : {
   __exidx_start = .;
   *(.ARM.exidx*)
   *(.gnu.linkonce.armexidx.*)
   __exidx_end = .;
} > rt-vram1_base_addr

.ARM.attributes : {
   __ARM.attributes_start = .;
   *(.ARM.attributes)
   __ARM.attributes_end = .;
} > rt-vram1_base_addr

.sdata : {
   __sdata_start = .;
   *(.sdata)
   *(.sdata.*)
   *(.gnu.linkonce.s.*)
   __sdata_end = .;
} > rt-vram1_base_addr

.tdata : {
   __tdata_start = .;
   *(.tdata)
   *(.tdata.*)
   *(.gnu.linkonce.td.*)
   __tdata_end = .;
} > rt-vram1_base_addr

.bss (NOLOAD) : {
   . = ALIGN(4);
   __bss_start__ = .;
   *(.bss)
   *(.bss.*)
   *(.gnu.linkonce.b.*)
   *(.sbss)
   *(.sbss.*)
   *(.gnu.linkonce.sb.*)
   *(.tbss)
   *(.tbss.*)
   *(.gnu.linkonce.tb.*)
   *(COMMON)
   . = ALIGN(4);
   __bss_end__ = .;
} > rt-vram1_base_addr

/* Generate Stack and Heap definitions */

.heap (NOLOAD) : {
   . = ALIGN(16);
   HeapBase = .;
   __heap_start__ = .;
   end = __heap_start__;
   _end = end;
   __end = end;
   . += _HEAP_SIZE;
   _heap_end = .;
   HeapLimit = .;
} > rt-vram1_base_addr

.stack (NOLOAD) : {
   . = ALIGN(16);
   _irq_stack_end = .;
   . += _IRQ_STACK_SIZE;
   __irq_stack = .;

   _supervisor_stack_end = .;
   . += _SVC_STACK_SIZE;
   . = ALIGN(16);
   __supervisor_stack = .;

   _abort_stack_end = .;
   . += _ABORT_STACK_SIZE;
   . = ALIGN(16);
   __abort_stack = .;

   _fiq_stack_end = .;
   . += _FIQ_STACK_SIZE;
   . = ALIGN(16);
   __fiq_stack = .;

   . = ALIGN(16);
   _undef_stack_end = .;
   . += _UNDEF_STACK_SIZE;
   . = ALIGN(16);
   __undef_stack = .;
   
   /* SYS mode stack - Using for SystemInit(), main() and before FreeRTOS pre-scheduler */
   . = ALIGN(16);
   _sys_stack_end = .;
   . += _SYS_STACK_SIZE;
   . = ALIGN(16);
   __stack = .;

   . = ALIGN(16);
   _hyp_stack_end = .;
   . += _HYP_STACK_SIZE;
   . = ALIGN(16);
   __hyp_stack = .;
} > rt-vram1_base_addr

}

ASSERT(__kernel_region_start__ == ORIGIN(rt-vram1_base_addr),                   "MPU: .text must start at RAM base")
ASSERT((_TCM_SIZE & (_TCM_SIZE - 1)) == 0 && _TCM_SIZE >= 64,                   "TCM: _TCM_SIZE must be power of 2 and >= 64")
ASSERT((__tcm_start__ & (_TCM_SIZE - 1)) == 0,                                  "TCM: __tcm_start__ not aligned to _TCM_SIZE")
ASSERT((ORIGIN(rt-vram1_base_addr) & 0x3F) == 0,                                "MPU: RAM base not 64B aligned")
ASSERT(((ORIGIN(rt-vram1_base_addr) + LENGTH(rt-vram1_base_addr)) & 0x3F) == 0, "MPU: RAM end not 64B aligned")
ASSERT((__kernel_region_end__ & 0x3F) == 0,                                     "MPU: __kernel_region_end__ not 64B aligned")
ASSERT((__tcm_start__         & 0x3F) == 0,                                     "MPU: __tcm_start__ not 64B aligned")
ASSERT((__tcm_end__           & 0x3F) == 0,                                     "MPU: __tcm_end__ not 64B aligned")
ASSERT((__ro_region_end__     & 0x3F) == 0,                                     "MPU: __ro_region_end__ not 64B aligned")
ASSERT(__ro_region_end__ > __tcm_end__,                                         "MPU: RO region is empty")
