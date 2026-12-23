/* Added to YAUL's linker script: the 1 MB of low work RAM (sat_lwram.h,
 * D-LOW-1). .low goes into LOW.BIN on the disc, which sat_low.c reads at the
 * start; the rest starts as zeros. */

MEMORY {
  lowram : ORIGIN = 0x00200000, LENGTH = 0x00100000
}

SECTIONS
{
  .low 0x00200000 :
  {
     _sat_low_start = .;
     *(.low.text .low.text.*)
     . = ALIGN (16);
     *(.low.rodata .low.rodata.* .low.data .low.data.*)
     . = ALIGN (16);
     _sat_low_end = .;
  } > lowram

  .low_zero (NOLOAD) :
  {
     _sat_low_zero_start = .;
     *(.low.bss .low.bss.* sat_lwram)
     . = ALIGN (16);
     _sat_low_zero_end = .;
  } > lowram

  .low_uncached (0x20000000 | _sat_low_zero_end) (NOLOAD) :
  {
     *(sat_lwram_uncached)
     . = ALIGN (16);
     _sat_low_uncached_end = .;
  }
}

ASSERT (_sat_low_uncached_end <= 0x20300000, "low work RAM is full")
