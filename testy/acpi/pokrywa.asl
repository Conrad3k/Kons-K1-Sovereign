/* K1 tests (0.29.8): the lid of a laptop for QEMU, which has none (-acpitable file=...aml): the kernel's ACPI button driver
 * then sees "Lid Switch" like on a real laptop. The lid is closed while the I/O port 0x82 (the page register of the unused
 * DMA channel 3) holds 1; the test writes it from the QEMU monitor: "o /b 0x82 1". There is no notification of the change —
 * the kernel asks for the lid's state after every sleep. */
DefinitionBlock ("", "SSDT", 2, "K1", "POKRYWA", 1)
{
    Scope (\_SB)
    {
        OperationRegion (K1PO, SystemIO, 0x82, One)
        Field (K1PO, ByteAcc, NoLock, Preserve) { ZAMK, 8 }
        Device (K1LD)
        {
            Name (_HID, EisaId ("PNP0C0D"))
            Method (_LID, 0, NotSerialized) { Return (LNotEqual (ZAMK, One)) }
        }
    }
}
