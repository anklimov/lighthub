/* nRF52840 DK, bare NVMC. Keep the final 10 pages out of the image. */
GROUP(-lgcc -lc -lnosys)
MEMORY
{
  FLASH (rx) : ORIGIN = 0, LENGTH = 1024K - 10 * 4K
  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 256K
  CODE_RAM (rwx) : ORIGIN = 0x800000, LENGTH = 256K
}
LD_MAX_SIZE = LENGTH(FLASH);
INCLUDE "nrf_common.ld"
