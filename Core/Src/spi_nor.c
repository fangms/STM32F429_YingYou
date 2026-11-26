#include "spi_nor.h"
#include <string.h>

void SpiNor_Init(SpiNor *n, NorBus bus)
{ memset(n, 0, sizeof *n); n->bus = bus; bus.select(bus.context, false); }
static NorResult Command(SpiNor *n, const uint8_t *cmd, size_t count,
                         const uint8_t *in, uint8_t *out, size_t size)
{
  n->bus.select(n->bus.context, true);
  bool ok = n->bus.transmit(n->bus.context, cmd, count);
  if (ok && in != NULL) ok = n->bus.transmit(n->bus.context, in, size);
  if (ok && out != NULL) ok = n->bus.receive(n->bus.context, out, size);
  n->bus.select(n->bus.context, false); /* Also release CS on every transfer failure. */
  return ok ? NOR_OK : NOR_IO;
}
NorResult SpiNor_Status(SpiNor *n)
{
  const uint8_t a = 0x05u, b = 0x35u;
  NorResult r = Command(n, &a, 1u, NULL, &n->sr1, 1u);
  return r == NOR_OK ? Command(n, &b, 1u, NULL, &n->sr2, 1u) : r;
}
NorResult SpiNor_Probe(SpiNor *n)
{
  const uint8_t cmd = 0x9Fu;
  n->identified = false;
  NorResult r = Command(n, &cmd, 1u, NULL, n->id, 3u);
  if (r != NOR_OK) return r;
  if (n->id[0] != 0xEFu || (n->id[1] != 0x40u && n->id[1] != 0x70u) || n->id[2] != 0x18u) return NOR_ID;
  n->identified = true;
  return SpiNor_Status(n);
}
static bool Range(uint32_t address, size_t size)
{ return size > 0u && address < SPI_NOR_CAPACITY && size <= SPI_NOR_CAPACITY - address; }
NorResult SpiNor_Read(SpiNor *n, uint32_t address, uint8_t *data, size_t size)
{
  if (!n->identified) return NOR_ID;
  if (data == NULL || !Range(address, size)) return NOR_RANGE;
  const uint8_t cmd[] = {0x03u, (uint8_t)(address >> 16u), (uint8_t)(address >> 8u), (uint8_t)address};
  return Command(n, cmd, sizeof cmd, NULL, data, size);
}
static NorResult WriteEnable(SpiNor *n)
{
  if (!n->identified) return NOR_ID;
  NorResult r = SpiNor_Status(n);
  if (r != NOR_OK) return r;
  if ((n->sr1 & 1u) != 0u) return NOR_BUSY;
  /* Refuse all BP/TB/SEC and CMP protection combinations. Never clear protection. */
  if ((n->sr1 & 0x7Cu) != 0u || (n->sr2 & 0x40u) != 0u) return NOR_PROTECTED;
  const uint8_t cmd = 0x06u;
  r = Command(n, &cmd, 1u, NULL, NULL, 0u);
  if (r == NOR_OK) r = SpiNor_Status(n);
  if (r != NOR_OK) return r;
  if ((n->sr1 & 1u) != 0u) return NOR_BUSY;
  return (n->sr1 & 2u) != 0u ? NOR_OK : NOR_WEL;
}
NorResult SpiNor_Program(SpiNor *n, uint32_t address, const uint8_t *data, size_t size)
{
  if (data == NULL || !Range(address, size) || size > SPI_NOR_PAGE - address % SPI_NOR_PAGE) return NOR_RANGE;
  NorResult r = WriteEnable(n);
  if (r != NOR_OK) return r;
  const uint8_t cmd[] = {0x02u, (uint8_t)(address >> 16u), (uint8_t)(address >> 8u), (uint8_t)address};
  return Command(n, cmd, sizeof cmd, data, NULL, size);
}
NorResult SpiNor_Erase4K(SpiNor *n, uint32_t address)
{
  if (!Range(address, SPI_NOR_SECTOR) || address % SPI_NOR_SECTOR != 0u) return NOR_RANGE;
  NorResult r = WriteEnable(n);
  if (r != NOR_OK) return r;
  const uint8_t cmd[] = {0x20u, (uint8_t)(address >> 16u), (uint8_t)(address >> 8u), (uint8_t)address};
  return Command(n, cmd, sizeof cmd, NULL, NULL, 0u);
}
const char *SpiNor_ResultName(NorResult r)
{
  static const char *const names[] = {"OK", "SPI-IO", "JEDEC-ID", "ADDRESS", "BUSY", "PROTECTED", "WEL"};
  return (unsigned)r < sizeof names / sizeof names[0] ? names[r] : "UNKNOWN";
}
