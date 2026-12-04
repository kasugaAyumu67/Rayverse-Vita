#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/processmgr.h>

// Fase 0: pantalla negra hasta que se pulse START. Solo prueba el toolchain y el VPK.
int main(void) {
    SceCtrlData pad;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    for (;;) {
        sceCtrlPeekBufferPositive(0, &pad, 1);
        if (pad.buttons & SCE_CTRL_START) {
            break;
        }
        sceDisplayWaitVblankStart();
    }
    sceKernelExitProcess(0);
    return 0;
}
