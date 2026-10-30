/* PROBE D1 — diagnostico (NAO e a NOVA; descartavel).
 * Substitui o payload NOVA em 0x00DA4000. O Gate (sucesso) entra aqui.
 * Pinta a tela de VERMELHO via a rotina de LCD do stock e RETORNA a 0x00D0DD38.
 * Objetivo: separar falha de Gate (cai no fallback -> Gravador stock),
 * de render (cor aparece -> Gate+LCD ok, falha e no bootstrap da NOVA),
 * de contexto/ABI (tela em branco -> nem LCD trivial sai no sucesso).
 */
#include <stdint.h>

typedef struct {
    uint8_t cmd, pad0;
    uint16_t x, y, pad1, w, h;
    uint8_t pad2[5], flag, pad3[6];
} req_t;

extern void sl_lcd_write(void *dev, const void *px, uint32_t zero, req_t *r); /* 0x00D637AA */

#define W     128
#define H     160
#define STRIP 16
#define COLOR 0xF800u   /* RGB565 vermelho */

/* Funcao unica -> fica em 0x00DA4000; o Gate entra por 0x00DA4001 (thumb). */
void probe_entry(void) {
    volatile uint16_t *buf = (volatile uint16_t *)0x0086B000u;   /* RAM livre (janela NOVA) */
    void *dev  = *(void *volatile *)0x0081D3B4u;                 /* sl_lcd_dev */
    uint8_t *disp = *(uint8_t *volatile *)0x0081D198u;           /* sl_disp_def */
    uint8_t *idv  =  (uint8_t *)0x0081CDF8u;                     /* sl_indev_drv */
    uint8_t *t;
    req_t r;
    unsigned i, k;
    int y, h;

    /* Pausa a GUI stock (mesmo padrao do port.c) para a cor nao ser sobrescrita. */
    if (disp && (t = *(uint8_t **)(disp + 4))) t[20] |= 1u;
    if ((t = *(uint8_t **)(idv + 20)))         t[20] |= 1u;

    for (i = 0; i < (unsigned)(W * STRIP); i++) buf[i] = COLOR;
    if (!dev) return;

    for (y = 0; y < H; y += STRIP) {
        h = (H - y < STRIP) ? (H - y) : STRIP;
        for (k = 0; k < sizeof r; k++) ((uint8_t *)&r)[k] = 0;
        r.cmd = 4; r.x = 0; r.y = (uint16_t)y; r.w = W; r.h = (uint16_t)h; r.flag = 1;
        sl_lcd_write(dev, (const void *)buf, 0, &r);
    }
    /* retorna -> bx lr -> 0x00D0DD38 (switch_page conclui) */
}
