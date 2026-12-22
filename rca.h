/**
 * @file    rca.h
 * @brief   Composite PAL RCA video streaming library for STM32F1 (72 MHz)
 *
 * Uses one general-purpose timer (e.g. TIM3), one SPI peripheral (e.g. SPI1
 * MOSI), and its TX DMA channel (e.g. DMA1_Channel3) to output a 200x120
 * monochrome composite PAL video signal (doubled scanlines).
 *
 * CubeMX / Hardware Requirements (at 72 MHz SYSCLK):
 *   1. SPI (e.g. SPI1): Master, TX-only or 2-lines, 8-bit, MSB first,
 *      CPOL = Low, CPHA = 1 Edge, ~4.5 MHz baud (Prescaler 16 on 72 MHz APB2
 *      or Prescaler 8 on 36 MHz APB1).
 *   2. DMA (e.g. DMA1_Channel3 for SPI1_TX): DMA controller clock enabled.
 *   3. Timer (e.g. TIM3): 72 MHz timer clock, CH2 configured as PWM output pin
 *      (sync output), global timer IRQ enabled at highest NVIC priority (0, 0).
 *   4. In stm32f1xx_it.c, call pal_tim_isr() (or pal_tim3_isr()) at the top of
 *      the timer's IRQHandler and return immediately:
 *          void TIM3_IRQHandler(void) {
 *              pal_tim_isr();
 *              return;
 *          }
 *   5. In main():
 *          rca_init(TIM3, SPI1, DMA1_Channel3);
 *          pal_start();
 *          drawString(10, 10, "HELLO PAL");
 */

#ifndef INC_RCA_H_
#define INC_RCA_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"
#include <stdint.h>

/* Framebuffer dimensions */
#define FB_WIDTH_BYTES       25                  /* 200 pixels wide */
#define FB_WIDTH             (FB_WIDTH_BYTES * 8)
#define FB_STRIDE            26                  /* +1 extra 0x00 byte so MOSI ends LOW */
#define FB_HEIGHT            120                 /* 120 rows (doubled to 240 PAL lines) */

/* PAL timing constants (@ 72 MHz timer clock) */
#define LINE_TICKS           4608                /* 64.0 us */
#define HSYNC_TICKS          338                 /* 4.7 us */
#define VSYNC_TICKS          4270                /* 59.3 us */
#define VIDEO_START          864                 /* 12.0 us */
#define VIDEO_TRIGGER_OFFSET 500                 /* Delay ticks to cancel ISR jitter */

#define PAL_TOTAL_LINES      312                 /* Total scanlines per non-interlaced PAL frame */
#define PAL_VSYNC_LINES      3                   /* Number of VSYNC lines */
#define PAL_ACTIVE_START     40                  /* First active video scanline */
#define PAL_ACTIVE_END       240                 /* End of active video scanlines */

/* Music sheet layout constants */
#define SHEET_WIDTH          180                 /* Total staff width in pixels (fits 200px screen) */
#define SHEET_GAP            6                   /* Pixels between staff lines (3px per pitch step) */
#define SHEET_NOTES          5                   /* Default note count for drawMusicSheet() */

/* Exposed peripheral handles & framebuffer state */
extern TIM_TypeDef *_timer;
extern SPI_TypeDef *_spi;
extern DMA_Channel_TypeDef *_dma;
extern uint8_t fb[FB_HEIGHT][FB_STRIDE];
extern volatile uint16_t current_line;

/* Hardware setup & PAL video lifecycle */
void rca_init(TIM_TypeDef *timer, SPI_TypeDef *spi, DMA_Channel_TypeDef *dma_channel);
void pal_start(void);
void pal_stop(void);
void pal_pause(void);
void pal_resume(void);
void pal_tim_isr(void);
void pal_tim3_isr(void);

/* Framebuffer & basic drawing primitives */
void pal_clear(void);
void set_pixel(int x, int y, int on);
void pal_draw_hline(int x, int y, int len, int on);
void pal_draw_vline(int x, int y, int len, int on);

/* 5x7 ASCII font & custom glyph rendering */
void drawCharScaled(int x, int y, char c, int scale);
void drawStringScaled(int x, int y, const char *str, int scale);
void drawString(int x, int y, const char *str);
void draw_glyph(int x, int y, const uint8_t glyph[7], int scale);
void draw_hello(int x, int y, int scale);

/* Musical staff & note rendering */
void drawMusicSheetN(int x, int y, const char **notes, int count);
void drawMusicSheet(int x, int y, const char **notes);

#ifdef __cplusplus
}
#endif

#endif /* INC_RCA_H_ */
