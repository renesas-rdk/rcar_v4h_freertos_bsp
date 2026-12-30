MEMORY
{
   rt-vram1_base_addr : ORIGIN = 0xE2100000, LENGTH = 0xA00000 /* 10 MiB */
   dram_base_addr : ORIGIN = 0x40100000, LENGTH = 0xA00000     /* 10 MiB */

   /* One 1 MiB slice per channel inside the CR<->CA shared window.
    * Origins must stay 1 MiB aligned: device_memory_map.h derives
    * the vring and RPMsg-pool addresses from them.
    */
   remote_proc_rsc_table : ORIGIN = 0x96600000, LENGTH = 0x1000
   remote_proc_rsc_table_1 : ORIGIN = 0x96700000, LENGTH = 0x1000
   remote_proc_rsc_table_2 : ORIGIN = 0x96800000, LENGTH = 0x1000
}

/* --- BSP Configuration Symbols --- */
/* 0 = Enable logs output (Default), 1 = Disable logs output */
__CONFIG_SILENT_CONSOLE__ = 0;

ENTRY(_Reset)
