/* Arrencada i taula de vectors (ordre dels IRQ: IRQn_Type de hc32l13x.h). */
#include <stdint.h>

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);
void SysTick_Handler(void);

/* Qualsevol fallada s'atura aqui. No es toca cap registre de GPIO. */
void Default_Handler(void) { for (;;) { } }

void Reset_Handler(void)
{
    uint32_t *s = &_sidata, *d = &_sdata;
    while (d < &_edata) { *d++ = *s++; }
    for (d = &_sbss; d < &_ebss; ) { *d++ = 0u; }
    (void)main();
    for (;;) { }
}

typedef void (*vec_t)(void);
__attribute__((section(".isr_vector"), used))
static const vec_t vectors[16 + 32] = {
    (vec_t)&_estack,
    Reset_Handler,
    Default_Handler,                    /* NMI       */
    Default_Handler,                    /* HardFault */
    0, 0, 0, 0, 0, 0, 0,
    Default_Handler,                    /* SVC       */
    0, 0,
    Default_Handler,                    /* PendSV    */
    SysTick_Handler,
    [16 ... 47] = Default_Handler       /* cap IRQ de periferic habilitat */
};
