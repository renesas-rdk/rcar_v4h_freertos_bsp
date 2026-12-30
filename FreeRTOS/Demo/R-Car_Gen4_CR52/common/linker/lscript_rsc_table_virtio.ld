SECTIONS
{
.resource_table (NOLOAD) : {
    __resource_table_start = .;
    . = ALIGN(4);
    KEEP(*(.resource_table))
    __resource_table_end = .;
} > remote_proc_rsc_table

.resource_table1 (NOLOAD) : {
    __resource_table1_start = .;
    . = ALIGN(4);
    KEEP(*(.resource_table1))
    __resource_table1_end = .;
} > remote_proc_rsc_table_1

.resource_table2 (NOLOAD) : {
    __resource_table2_start = .;
    . = ALIGN(4);
    KEEP(*(.resource_table2))
    __resource_table2_end = .;
} > remote_proc_rsc_table_2

}

ASSERT((ORIGIN(remote_proc_rsc_table)   % 0x100000) == 0, "ch0 slice base must be 1 MiB aligned")
ASSERT((ORIGIN(remote_proc_rsc_table_1) % 0x100000) == 0, "ch1 slice base must be 1 MiB aligned")
ASSERT((ORIGIN(remote_proc_rsc_table_2) % 0x100000) == 0, "ch2 slice base must be 1 MiB aligned")
ASSERT(__resource_table_end - __resource_table_start <= 0x500, "resource table must not reach NOTIFY_FLAG_OFFSET")
