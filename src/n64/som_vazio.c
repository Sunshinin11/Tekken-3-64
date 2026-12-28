/* Pecas do sintetizador do PS1 (sequencias, eco, volumes do chip) que sound.c ainda chama. O som do N64 esta todo em snd.c; aqui nada acontece. */
#include "xport.h"
#include "psx.h"
#include "psx_spu.h"
SpuSequenceScheduler spu_sequence_scheduler;
SpuSequenceHandlers spu_sequence_handlers;
SpuVoiceModulationCallbacks spu_voice_modulation_callbacks;
SpuVmState *spu_vm_state(void)
{
    static SpuVmState s;
    return &s;
}
int snd_is_mono(void) { return spu_vm_state()->mono_mode == 1; }
void snd_key_off(int v);
uint32 spu_sequence_vm_key_off_now(void)
{
    snd_key_off(spu_vm_state()->note.voice);
    return 0;
}
