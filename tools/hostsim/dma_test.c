/*
 * dma_test.c - tests that a DMA transfer to or from an address with no
 * memory ends with a bus error, in Previous's dma.c.
 *
 *   make -C tools/hostsim build/dma_test && tools/hostsim/build/dma_test
 *
 * A bus error only sets hardware_bus_error since WinUAE 6.1.0 beta24
 * (src/patches/previous_cpu_fixes.diff). The transfer must stop at the
 * address, its channel say so, and nothing be left for the CPU's next
 * access to take as its own. Here the bus is the test's: memory from 0 to
 * 0xFFFF, and nothing above. No ROMs needed.
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#include "main.h"
#include "configuration.h"
#include "cycInt.h"
#include "dma.h"
#include "dsp.h"
#include "esp.h"
#include "ethernet.h"
#include "floppy.h"
#include "m68000.h"
#include "mmu_common.h"
#include "mo.h"
#include "printer.h"
#include "scsi.h"
#include "snd.h"
#include "sysReg.h"

/* dma.c's channels */
extern struct {
	uint32_t csr, saved_next, saved_limit, saved_start, saved_stop;
	uint32_t next, limit, start, stop, direction;
} dma[12];
enum { SCC = 5, M2R = 10, R2M = 11 };

#define ENABLE   0x01000000
#define COMPLETE 0x08000000
#define BUSEXC   0x10000000

/* ---- The bus ------------------------------------------------------------ */

static uint8_t ram[0x10000];
static unsigned past;               /* accesses with no memory */
int hardware_bus_error;

static int missing(uaecptr a)
{
	if (a < sizeof(ram))
		return 0;
	past++;
	hardware_bus_error = 1;
	return 1;
}
static uae_u32 bget(uaecptr a) { return missing(a) ? 0 : ram[a]; }
static void bput(uaecptr a, uae_u32 v) { if (!missing(a)) ram[a] = v; }
static uae_u32 lget(uaecptr a) { return missing(a) ? 0 : ram[a]; }
static void lput(uaecptr a, uae_u32 v) { if (!missing(a)) ram[a] = v; }

mem_get_func bank_lget[65536], bank_bget[65536];
mem_put_func bank_lput[65536], bank_bput[65536];

/* ---- TRY and CATCH, as cpummu.c has them (one deep is enough) ----------- */

uae_jmp_buf __exbuf;
int __exvalue;
static int depth;
uae_jmp_buf *__poptry(void) { depth--; return &__exbuf; }
void __pushtry(uae_jmp_buf *j) { (void) j; depth++; }
int __is_catched(void) { return depth > 0; }

/* ---- What else dma.c needs, unused here --------------------------------- */

uint32_t IoAccessCurrentAddress, IoAccessMask;
uae_u8 *NEXTIo;
SCSIBusStatus SCSIbus;
OpticalDiskBuffer ecc_buffer[2];
int eccin, eccout;
EthernetBuffer enet_rx_buffer, enet_tx_buffer;
ESPDMASTATUS esp_dma;
uint8_t floppy_select, saved_nibble;
FloppyBuffer flp_buffer;
PrinterBuffer lp_buffer;
uint8_t snd_buffer[SND_BUFFER_SIZE];
int snd_buffer_len;
CNF_PARAMS ConfigureParams;

void CycInt_AddCyclesEvent(uint64_t cycles, event_id i) { (void) cycles; (void) i; }
void CycInt_UpdateCyclesEvent(uint64_t cycles, event_id i) { (void) cycles; (void) i; }
void CycInt_RemovePendingEvent(event_id i) { (void) i; }
void ESP_DMA_set_status(void) {}
bool ESP_Send_Ready(void) { return false; }
uint8_t ESP_Send_Data(void) { return 0; }
bool ESP_Receive_Ready(void) { return false; }
void ESP_Receive_Data(uint8_t val) { (void) val; }
void DSP_SetIRQB(void) {}
void set_interrupt(uint32_t intr, uint8_t state) { (void) intr; (void) state; }
void Log_PrintfInt(LOGTYPE type, const char *format, ...) { (void) type; (void) format; }

/* ---- The tests ---------------------------------------------------------- */

static int failures;
#define CHECK(cond, what) do { \
	if (cond) printf("PASS  dma: %s\n", what); \
	else { printf("FAIL  dma: %s (line %d)\n", what, __LINE__); failures++; } \
} while (0)

static void m2m(uint32_t from, uint32_t to)
{
	past = 0;
	dma[M2R].csr = dma[R2M].csr = ENABLE;
	dma[M2R].next = from;
	dma[M2R].limit = from + 16;
	dma[R2M].next = to;
	dma[R2M].limit = to + 16;
	dma_m2m_write_memory();
}

int main(void)
{
	int i;
	for (i = 0; i < 65536; i++) {
		bank_lget[i] = lget;
		bank_bget[i] = bget;
		bank_lput[i] = lput;
		bank_bput[i] = bput;
	}
	for (i = 0; i < 16; i++)
		ram[0x100 + i] = i + 1;

	m2m(0x100, 0x200);
	CHECK(memcmp(ram + 0x100, ram + 0x200, 16) == 0 && past == 0, "memory to memory");
	CHECK(!(dma[M2R].csr & BUSEXC) && !(dma[R2M].csr & BUSEXC), "no bus error in it");

	m2m(0x100, 0xFFF8);
	CHECK((dma[R2M].csr & BUSEXC) && !(dma[R2M].csr & ENABLE), "a write past memory is a bus error");
	CHECK(past == 1 && dma[R2M].next == 0x10000, "it stops at the address");
	CHECK(!hardware_bus_error, "nothing left for the CPU");

	hardware_bus_error = 0;
	m2m(0xFFF8, 0x300);
	CHECK((dma[M2R].csr & BUSEXC) && !(dma[M2R].csr & ENABLE), "a read past memory is a bus error");
	CHECK(past == 1 && dma[M2R].next == 0x10000, "it stops at the address");
	CHECK(!hardware_bus_error, "nothing left for the CPU");

	hardware_bus_error = 0;
	dma[SCC].csr = ENABLE;
	dma[SCC].next = 0x20000;
	dma[SCC].limit = 0x20010;
	dma_scc_read_memory();
	CHECK((dma[SCC].csr & BUSEXC) && !hardware_bus_error, "the serial port's too");
	CHECK(depth == 0, "every TRY ended");

	return failures != 0;
}
