/* vita-elf-create appends SCE module/import metadata to the RX segment.
 * Reserve address space before RW data; an ordinary page boundary can leave
 * less room than that metadata needs as code size changes. No data is added. */
SECTIONS
{
    . = . + 0x4000;
}
INSERT AFTER .eh_frame;
