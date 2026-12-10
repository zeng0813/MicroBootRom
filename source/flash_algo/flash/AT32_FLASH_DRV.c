#include "../flash_algo.h"
#include "AT32_FLASH_DEV.c"

#ifdef AT32F421C8T7

#define AT32_FLASH_PAGE_SIZE   1024u

/*
 * 若工程定义了 App 分区（APP_PART_ADDR/APP_PART_SIZE），
 * 仅允许在 App 分区内擦写，避免误伤 Bootloader 与数据区。
 */
#ifdef APP_PART_ADDR
#define AT32_APP_REGION_START  APP_PART_ADDR
#define AT32_APP_REGION_END    (APP_PART_ADDR + APP_PART_SIZE)

static int at32_flash_app_range(uint32_t addr, uint32_t size)
{
    return (addr >= AT32_APP_REGION_START) &&
           (size > 0u) &&
           ((addr + size) <= AT32_APP_REGION_END);
}
#else
#define at32_flash_app_range(addr, size)   (1)
#endif

/*
 *  Initialize Flash Programming Functions
 *    Parameter:      adr:  Device Base Address
 *                    clk:  Clock Frequency (Hz)
 *                    fnc:  Function Code (1 - Erase, 2 - Program, 3 - Verify)
 *    Return Value:   0 - OK,  1 - Failed
 */
static int32_t Init(uint32_t adr, uint32_t clk, uint32_t fnc)
{
    (void)adr;
    (void)clk;
    (void)fnc;

    flash_unlock();

    /* 清除上一次操作可能残留的错误标志，避免后续字编程直接返回错误 */
    flash_flag_clear(FLASH_PRGMERR_FLAG);
    flash_flag_clear(FLASH_EPPERR_FLAG);

    return 0;
}

/*
 *  De-Initialize Flash Programming Functions
 *    Parameter:      fnc:  Function Code (1 - Erase, 2 - Program, 3 - Verify)
 *    Return Value:   0 - OK,  1 - Failed
 */
static int32_t UnInit(uint32_t fnc)
{
    (void)fnc;

    flash_lock();
    return 0;
}

/*
 *  Erase complete Flash Memory
 *    Return Value:   0 - OK,  1 - Failed
 */
static int32_t EraseChip(void)
{
#ifdef APP_PART_ADDR
    /* 分区模式下禁止全片擦除 */
    return 1;
#else
    return (flash_internal_all_erase() == FLASH_OPERATE_DONE) ? 0 : 1;
#endif
}

/*
 *  Erase Sector in Flash Memory
 *    Parameter:      adr:  Sector Address
 *    Return Value:   0 - OK,  1 - Failed
 */
static int32_t EraseSector(uint32_t adr)
{
    /* MicroBoot 可能传入非页对齐地址（如 magic 区 0xEF40），按 1KB 页向下对齐 */
    uint32_t page = adr & ~(AT32_FLASH_PAGE_SIZE - 1u);

    if (!at32_flash_app_range(page, AT32_FLASH_PAGE_SIZE)) {
        return 1;
    }

    return (flash_sector_erase(page) == FLASH_OPERATE_DONE) ? 0 : 1;
}

/*
 *  Program Page in Flash Memory
 *    Parameter:      adr:  Page Start Address
 *                    sz:   Page Size
 *                    buf:  Page Data
 *    Return Value:   0 - OK,  1 - Failed
 *
 *  AT32F421 按 32bit 字编程；末尾不足 4 字节时以 0xFF 补齐后写入。
 */
static int32_t ProgramPage(uint32_t addr, uint32_t sz, uint8_t* buf)
{
    if ((sz == 0u) || ((addr & 3u) != 0u) || !at32_flash_app_range(addr, sz)) {
        return 1;
    }

    for (uint32_t i = 0; i < sz; i += 4) {
        uint32_t wdata = 0xFFFFFFFF;
        uint32_t remain = sz - i;
        uint32_t n = (remain >= 4) ? 4 : remain;

        memcpy(&wdata, buf + i, n);

        if (flash_word_program(addr + i, wdata) != FLASH_OPERATE_DONE) {
            return 1;
        }
        if (*(volatile uint32_t *)(addr + i) != wdata) {
            return 1;
        }
    }
    return 0;
}

const  flash_algo_t  onchip_flash_device = {
    .tFlashops.Init = Init,
    .tFlashops.UnInit = UnInit,
    .tFlashops.EraseChip = EraseChip,
    .tFlashops.EraseSector = EraseSector,
    .tFlashops.Program = ProgramPage,
    .tFlashops.Read = NULL,
    .ptFlashDev = &FlashDevice,
};
#endif
