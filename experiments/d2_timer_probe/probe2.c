/* PROBE D2 — diagnostico do agendamento do timer 'pump' (NAO e a NOVA).
 * Baseado no D1 (que pintou solido no hardware). Substitui o payload NOVA em
 * 0x00DA4000; o Gate (sucesso) entra em probe_entry.
 *
 * Estados visuais:
 *   AZUL  (0xF800 -> azul neste painel BGR): marcador inicial, ANTES do timer.
 *   BRANCO(0xFFFF): defensivo, so se sl_lv_timer_create retornar NULL.
 *                   (Pela desmontagem, ela NAO retorna erro: em falha de alocacao
 *                    trava em loop em 0x00D5904C. Logo o sinal real de "create
 *                    falhou" e o TRAVAMENTO, nao branco.)
 *   VERDE (0x07E0 -> verde em RGB565 E BGR565): o callback do timer executou e
 *                   completou a escrita no LCD.
 *
 * Contrato real (desmontado de 0x00D59020):
 *   void* sl_lv_timer_create(void(*cb)(void*), uint32_t period, void* user_data)
 *   callback: void cb(void* timer);  timer: period@0, cb@8, repeat@16, flags@20(bit0=paused)
 */
#include <stdint.h>

typedef struct { uint8_t cmd, pad0; uint16_t x, y, pad1, w, h; uint8_t pad2[5], flag, pad3[6]; } req_t;
extern void  sl_lcd_write(void *dev, const void *px, uint32_t zero, req_t *r);        /* 0x00D637AA */
extern void *sl_lv_timer_create(void (*cb)(void *), uint32_t period, void *ud);       /* 0x00D59020 */

#define W 128
#define H 160
#define STRIP 16
#define BLUE  0xF800u
#define WHITE 0xFFFFu
#define GREEN 0x07E0u
#define BUF  ((volatile uint16_t *)0x0086B000u)   /* RAM livre (janela NOVA), 4 KiB usados */
#define DEV  (*(void *volatile *)0x0081D3B4u)     /* sl_lcd_dev */
#define DISP (*(uint8_t *volatile *)0x0081D198u)  /* sl_disp_def */
#define IDV  ((uint8_t *)0x0081CDF8u)             /* sl_indev_drv */

static void paint(uint16_t color) {
    volatile uint16_t *b = BUF;
    void *dev = DEV;
    req_t r; unsigned i, k; int y, h;
    for (i = 0; i < (unsigned)(W * STRIP); i++) b[i] = color;
    if (!dev) return;
    for (y = 0; y < H; y += STRIP) {
        h = (H - y < STRIP) ? (H - y) : STRIP;
        for (k = 0; k < sizeof r; k++) ((uint8_t *)&r)[k] = 0;
        r.cmd = 4; r.x = 0; r.y = (uint16_t)y; r.w = W; r.h = (uint16_t)h; r.flag = 1;
        sl_lcd_write(dev, (const void *)b, 0, &r);
    }
}

static void pause_stock(void) {
    uint8_t *t;
    if (DISP && (t = *(uint8_t **)(DISP + 4))) t[20] |= 1u;   /* refresh timer do display */
    if ((t = *(uint8_t **)(IDV + 20)))         t[20] |= 1u;   /* read timer do teclado */
}

/* Executa a partir do lv_timer_handler (ViewTask). Pausa o PROPRIO timer antes de
 * pintar: seta flags|bit0 (offset 20) — o handler passa a pular este timer
 * (0x00D5911C). Nao mexe na lista encadeada -> sem reentrancia nem starvation.
 * Resultado: pinta verde UMA vez, sem flush continuo de 20 ms. */
static void timer_cb(void *timer) {
    *((volatile uint8_t *)timer + 20) |= 1u;
    paint(GREEN);
}

/* 0x00DA4000; o Gate entra por 0x00DA4001 (thumb). */
void probe_entry(void) {
    void *t;
    pause_stock();                               /* condicao da AG6: GUI stock pausada */
    paint(BLUE);                                 /* marcador inicial, antes do timer */
    t = sl_lv_timer_create(timer_cb, 20, 0);     /* mesmo registro de timer da AG6 */
    if (!t) paint(WHITE);                        /* defensivo (nao dispara pelo contrato real) */
    /* retorna -> lr = 0x00D0DD38 (switch_page conclui) */
}
