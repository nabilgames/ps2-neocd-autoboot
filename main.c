#include <tamtypes.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <iopcontrol.h>
#include <iopheap.h>
#include <sbv_patches.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "logo_data.h"

static char target_elf[256] = "cdrom0:\\NEOCD.ELF;1";
static char target_rom[256] = "cdrom0:/NEOGEOCD/GAME.CUE";

static void reset_iop(void)
{
    SifInitRpc(0);
    while (!SifIopReset("", 0)) {};
    while (!SifIopSync()) {};
    SifInitRpc(0);
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
}

static void trim_line(char *s)
{
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || s[len - 1] == ' ' || s[len - 1] == '\t'))
    {
        s[len - 1] = '\0';
        len--;
    }
}

static void load_boot_cfg(void)
{
    FILE *fp = fopen("cdrom0:\\BOOT.CFG;1", "r");
    if (!fp)
        fp = fopen("cdfs:/BOOT.CFG", "r");
    if (!fp)
        return;

    char line[512];
    while (fgets(line, sizeof(line), fp))
    {
        trim_line(line);
        if (strncmp(line, "ELF=", 4) == 0 && line[4] != '\0')
        {
            strncpy(target_elf, line + 4, sizeof(target_elf) - 1);
            target_elf[sizeof(target_elf) - 1] = '\0';
        }
        else if (strncmp(line, "ROM=", 4) == 0 && line[4] != '\0')
        {
            strncpy(target_rom, line + 4, sizeof(target_rom) - 1);
            target_rom[sizeof(target_rom) - 1] = '\0';
        }
    }
    fclose(fp);
}

static void show_custom_logo(void)
{
    GSGLOBAL *gsGlobal = gsKit_init_global();
    GSTEXTURE tex;

    gsGlobal->Mode = GS_MODE_NTSC;
    gsGlobal->Interlace = GS_INTERLACED;
    gsGlobal->Field = GS_FIELD;
    gsGlobal->Width = 640;
    gsGlobal->Height = 448;
    gsGlobal->PSM = GS_PSM_CT32;
    gsGlobal->PSMZ = GS_PSMZ_16S;
    gsGlobal->DoubleBuffering = GS_SETTING_ON;
    gsGlobal->ZBuffering = GS_SETTING_OFF;

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    gsKit_init_screen(gsGlobal);
    gsKit_mode_switch(gsGlobal, GS_ONESHOT);

    memset(&tex, 0, sizeof(GSTEXTURE));
    tex.Width = LOGO_WIDTH;
    tex.Height = LOGO_HEIGHT;
    tex.PSM = GS_PSM_CT32;
    tex.Mem = (u32 *)logo_pixels;
    tex.Filter = GS_FILTER_LINEAR;

    gsKit_texture_upload(gsGlobal, &tex);

    /* Affiche le logo en plein écran pendant ~2.5 secondes (150 frames NTSC) */
    for (int i = 0; i < 150; i++)
    {
        gsKit_clear(gsGlobal, GS_SETREG_RGBAQ(0x00, 0x1E, 0x46, 0x80, 0x00));
        gsKit_prim_sprite_texture(gsGlobal, &tex,
                                  0.0f, 0.0f, 0.0f, 0.0f,
                                  640.0f, 448.0f,
                                  LOGO_WIDTH, LOGO_HEIGHT,
                                  1, GS_SETREG_RGBAQ(0x80, 0x80, 0x80, 0x80, 0x00));
        gsKit_queue_exec(gsGlobal);
        gsKit_sync_flip(gsGlobal);
    }

    gsKit_vram_clear(gsGlobal);
}

int main(int argc, char *argv[])
{
    char *exec_args[2];

    reset_iop();
    show_custom_logo();
    load_boot_cfg();

    exec_args[0] = target_elf;
    exec_args[1] = target_rom;

    LoadExecPS2(target_elf, 2, exec_args);

    return 0;
}
