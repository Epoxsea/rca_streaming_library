#include "rca.h"
#include <string.h>

/* Exposed peripheral handles & framebuffer state */
TIM_TypeDef *_timer = NULL;
SPI_TypeDef *_spi = NULL;
DMA_Channel_TypeDef *_dma = NULL;
uint8_t fb[FB_HEIGHT][FB_STRIDE];
volatile uint16_t current_line = 0;

/* Resolved DMA controller & IFCR clear mask for the selected DMA channel */
static DMA_TypeDef *_dma_ctrl = NULL;
static uint32_t _dma_ifcr_mask = 0;

/* 5x7 ASCII font (0x20 ' ' through 0x7E '~'), 5 columns per glyph, LSB = top row */
static const uint8_t pal_font5x7[95][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, /* 0x20 ' ' */
    {0x00, 0x00, 0x5F, 0x00, 0x00}, /* 0x21 '!' */
    {0x00, 0x07, 0x00, 0x07, 0x00}, /* 0x22 '"' */
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, /* 0x23 '#' */
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, /* 0x24 '$' */
    {0x23, 0x13, 0x08, 0x64, 0x62}, /* 0x25 '%' */
    {0x36, 0x49, 0x55, 0x22, 0x50}, /* 0x26 '&' */
    {0x00, 0x05, 0x03, 0x00, 0x00}, /* 0x27 ''' */
    {0x00, 0x1C, 0x22, 0x41, 0x00}, /* 0x28 '(' */
    {0x00, 0x41, 0x22, 0x1C, 0x00}, /* 0x29 ')' */
    {0x14, 0x08, 0x3E, 0x08, 0x14}, /* 0x2A '*' */
    {0x08, 0x08, 0x3E, 0x08, 0x08}, /* 0x2B '+' */
    {0x00, 0x50, 0x30, 0x00, 0x00}, /* 0x2C ',' */
    {0x08, 0x08, 0x08, 0x08, 0x08}, /* 0x2D '-' */
    {0x00, 0x60, 0x60, 0x00, 0x00}, /* 0x2E '.' */
    {0x20, 0x10, 0x08, 0x04, 0x02}, /* 0x2F '/' */
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, /* 0x30 '0' */
    {0x00, 0x42, 0x7F, 0x40, 0x00}, /* 0x31 '1' */
    {0x42, 0x61, 0x51, 0x49, 0x46}, /* 0x32 '2' */
    {0x21, 0x41, 0x45, 0x4B, 0x31}, /* 0x33 '3' */
    {0x18, 0x14, 0x12, 0x7F, 0x10}, /* 0x34 '4' */
    {0x27, 0x45, 0x45, 0x45, 0x39}, /* 0x35 '5' */
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, /* 0x36 '6' */
    {0x01, 0x71, 0x09, 0x05, 0x03}, /* 0x37 '7' */
    {0x36, 0x49, 0x49, 0x49, 0x36}, /* 0x38 '8' */
    {0x06, 0x49, 0x49, 0x29, 0x1E}, /* 0x39 '9' */
    {0x00, 0x36, 0x36, 0x00, 0x00}, /* 0x3A ':' */
    {0x00, 0x56, 0x36, 0x00, 0x00}, /* 0x3B ';' */
    {0x08, 0x14, 0x22, 0x41, 0x00}, /* 0x3C '<' */
    {0x14, 0x14, 0x14, 0x14, 0x14}, /* 0x3D '=' */
    {0x00, 0x41, 0x22, 0x14, 0x08}, /* 0x3E '>' */
    {0x02, 0x01, 0x51, 0x09, 0x06}, /* 0x3F '?' */
    {0x32, 0x49, 0x79, 0x41, 0x3E}, /* 0x40 '@' */
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, /* 0x41 'A' */
    {0x7F, 0x49, 0x49, 0x49, 0x36}, /* 0x42 'B' */
    {0x3E, 0x41, 0x41, 0x41, 0x22}, /* 0x43 'C' */
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, /* 0x44 'D' */
    {0x7F, 0x49, 0x49, 0x49, 0x41}, /* 0x45 'E' */
    {0x7F, 0x09, 0x09, 0x09, 0x01}, /* 0x46 'F' */
    {0x3E, 0x41, 0x49, 0x49, 0x7A}, /* 0x47 'G' */
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, /* 0x48 'H' */
    {0x00, 0x41, 0x7F, 0x41, 0x00}, /* 0x49 'I' */
    {0x20, 0x40, 0x41, 0x3F, 0x01}, /* 0x4A 'J' */
    {0x7F, 0x08, 0x14, 0x22, 0x41}, /* 0x4B 'K' */
    {0x7F, 0x40, 0x40, 0x40, 0x40}, /* 0x4C 'L' */
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, /* 0x4D 'M' */
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, /* 0x4E 'N' */
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, /* 0x4F 'O' */
    {0x7F, 0x09, 0x09, 0x09, 0x06}, /* 0x50 'P' */
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, /* 0x51 'Q' */
    {0x7F, 0x09, 0x19, 0x29, 0x46}, /* 0x52 'R' */
    {0x46, 0x49, 0x49, 0x49, 0x31}, /* 0x53 'S' */
    {0x01, 0x01, 0x7F, 0x01, 0x01}, /* 0x54 'T' */
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, /* 0x55 'U' */
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, /* 0x56 'V' */
    {0x3F, 0x40, 0x38, 0x40, 0x3F}, /* 0x57 'W' */
    {0x63, 0x14, 0x08, 0x14, 0x63}, /* 0x58 'X' */
    {0x07, 0x08, 0x70, 0x08, 0x07}, /* 0x59 'Y' */
    {0x61, 0x51, 0x49, 0x45, 0x43}, /* 0x5A 'Z' */
    {0x00, 0x7F, 0x41, 0x41, 0x00}, /* 0x5B '[' */
    {0x02, 0x04, 0x08, 0x10, 0x20}, /* 0x5C '\\' */
    {0x00, 0x41, 0x41, 0x7F, 0x00}, /* 0x5D ']' */
    {0x04, 0x02, 0x01, 0x02, 0x04}, /* 0x5E '^' */
    {0x40, 0x40, 0x40, 0x40, 0x40}, /* 0x5F '_' */
    {0x00, 0x01, 0x02, 0x04, 0x00}, /* 0x60 '`' */
    {0x20, 0x54, 0x54, 0x54, 0x78}, /* 0x61 'a' */
    {0x7F, 0x48, 0x44, 0x44, 0x38}, /* 0x62 'b' */
    {0x38, 0x44, 0x44, 0x44, 0x20}, /* 0x63 'c' */
    {0x38, 0x44, 0x44, 0x48, 0x7F}, /* 0x64 'd' */
    {0x38, 0x54, 0x54, 0x54, 0x18}, /* 0x65 'e' */
    {0x08, 0x7E, 0x09, 0x01, 0x02}, /* 0x66 'f' */
    {0x0C, 0x52, 0x52, 0x52, 0x3E}, /* 0x67 'g' */
    {0x7F, 0x08, 0x04, 0x04, 0x78}, /* 0x68 'h' */
    {0x00, 0x44, 0x7D, 0x40, 0x00}, /* 0x69 'i' */
    {0x20, 0x40, 0x44, 0x3D, 0x00}, /* 0x6A 'j' */
    {0x7F, 0x10, 0x28, 0x44, 0x00}, /* 0x6B 'k' */
    {0x00, 0x41, 0x7F, 0x40, 0x00}, /* 0x6C 'l' */
    {0x7C, 0x04, 0x18, 0x04, 0x78}, /* 0x6D 'm' */
    {0x7C, 0x08, 0x04, 0x04, 0x78}, /* 0x6E 'n' */
    {0x38, 0x44, 0x44, 0x44, 0x38}, /* 0x6F 'o' */
    {0x7C, 0x14, 0x14, 0x14, 0x08}, /* 0x70 'p' */
    {0x08, 0x14, 0x14, 0x18, 0x7C}, /* 0x71 'q' */
    {0x7C, 0x08, 0x04, 0x04, 0x08}, /* 0x72 'r' */
    {0x48, 0x54, 0x54, 0x54, 0x20}, /* 0x73 's' */
    {0x04, 0x3F, 0x44, 0x40, 0x20}, /* 0x74 't' */
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, /* 0x75 'u' */
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, /* 0x76 'v' */
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, /* 0x77 'w' */
    {0x44, 0x28, 0x10, 0x28, 0x44}, /* 0x78 'x' */
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, /* 0x79 'y' */
    {0x44, 0x64, 0x54, 0x4C, 0x44}, /* 0x7A 'z' */
    {0x00, 0x08, 0x36, 0x41, 0x00}, /* 0x7B '{' */
    {0x00, 0x00, 0x7F, 0x00, 0x00}, /* 0x7C '|' */
    {0x00, 0x41, 0x36, 0x08, 0x00}, /* 0x7D '}' */
    {0x10, 0x08, 0x08, 0x10, 0x08}  /* 0x7E '~' */
};

/* Demo 5x7 row-major glyphs used by draw_hello() */
static const uint8_t glyph_H[7] = {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};
static const uint8_t glyph_E[7] = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F};
static const uint8_t glyph_L[7] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F};
static const uint8_t glyph_O[7] = {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};

/* Resolve DMA controller base and channel global-interrupt-clear flag */
static void rca_resolve_dma(DMA_Channel_TypeDef *dma_channel) {
    uintptr_t addr = (uintptr_t)dma_channel;

#ifdef DMA2
    if (addr >= (uintptr_t)DMA2_Channel1_BASE && addr <= (uintptr_t)DMA2_Channel5_BASE) {
        uint32_t ch_idx = (uint32_t)((addr - (uintptr_t)DMA2_Channel1_BASE) /
                                     ((uintptr_t)DMA2_Channel2_BASE - (uintptr_t)DMA2_Channel1_BASE));
        _dma_ctrl = DMA2;
        _dma_ifcr_mask = (DMA_IFCR_CGIF1 << (ch_idx * 4U));
        return;
    }
#endif

    if (addr >= (uintptr_t)DMA1_Channel1_BASE && addr <= (uintptr_t)DMA1_Channel7_BASE) {
        uint32_t ch_idx = (uint32_t)((addr - (uintptr_t)DMA1_Channel1_BASE) /
                                     ((uintptr_t)DMA1_Channel2_BASE - (uintptr_t)DMA1_Channel1_BASE));
        _dma_ctrl = DMA1;
        _dma_ifcr_mask = (DMA_IFCR_CGIF1 << (ch_idx * 4U));
        return;
    }

    _dma_ctrl = NULL;
    _dma_ifcr_mask = 0;
}

void rca_init(TIM_TypeDef *timer, SPI_TypeDef *spi, DMA_Channel_TypeDef *dma_channel) {
    _timer = timer;
    _spi = spi;
    _dma = dma_channel;
    current_line = 0;

    rca_resolve_dma(dma_channel);
    pal_clear();
}

void pal_start(void) {
    if (!_timer || !_spi || !_dma) return;

    current_line = 0;

    /* Configure SPI for DMA TX and enable it */
    _spi->CR2 |= SPI_CR2_TXDMAEN;
    _spi->CR1 |= SPI_CR1_SPE;

    /* Point DMA channel to SPI->DR */
    _dma->CCR &= ~DMA_CCR_EN;
    _dma->CPAR = (uint32_t)(uintptr_t)&_spi->DR;
    _dma->CCR  = DMA_CCR_DIR | DMA_CCR_MINC | DMA_CCR_PL_1;

    /* Configure timer for 64 us PAL lines (PWM Mode 2 on CH2 sync output) */
    _timer->CR1   = 0;
    _timer->PSC   = 0;
    _timer->ARR   = LINE_TICKS - 1;
    _timer->CCMR1 = (7U << 12) | TIM_CCMR1_OC2PE; /* CH2: PWM Mode 2 + Preload */
    _timer->CCER  = TIM_CCER_CC2E;                /* Enable CH2 sync output */
    _timer->CCR2  = HSYNC_TICKS;                  /* Sync pulse width on CH2 */
    _timer->CCR1  = VIDEO_START;                  /* Video start trigger on CH1 */
    _timer->DIER  = TIM_DIER_UIE | TIM_DIER_CC1IE;
#ifdef TIM1
    if (_timer == TIM1) {
        _timer->BDTR |= TIM_BDTR_MOE;
    }
#endif
#ifdef TIM8
    if (_timer == TIM8) {
        _timer->BDTR |= TIM_BDTR_MOE;
    }
#endif
    _timer->EGR   = TIM_EGR_UG;
    _timer->CR1   = TIM_CR1_ARPE | TIM_CR1_CEN;
}

void pal_stop(void) {
    if (_timer) {
        _timer->CR1  &= ~TIM_CR1_CEN;
        _timer->DIER &= ~(TIM_DIER_UIE | TIM_DIER_CC1IE);
        _timer->CCER &= ~TIM_CCER_CC2E;
    }
    if (_dma) {
        _dma->CCR &= ~DMA_CCR_EN;
    }
    if (_spi) {
        _spi->CR2 &= ~SPI_CR2_TXDMAEN;
        _spi->CR1 &= ~SPI_CR1_SPE;
    }
}

void pal_pause(void) {
    if (!_timer) return;
    _timer->CR1 &= ~TIM_CR1_CEN;
}

void pal_resume(void) {
    if (!_timer) return;
    _timer->CR1 |= TIM_CR1_CEN;
}

void pal_tim_isr(void) {
    if (!_timer || !_dma || !_dma_ctrl) return;

    if (_timer->SR & TIM_SR_UIF) {
        _timer->SR &= ~TIM_SR_UIF;

        current_line++;
        if (current_line >= PAL_TOTAL_LINES) current_line = 0;

        uint16_t next_line = (current_line + 1 >= PAL_TOTAL_LINES) ? 0 : (current_line + 1);
        _timer->CCR2 = (next_line < PAL_VSYNC_LINES) ? VSYNC_TICKS : HSYNC_TICKS;
    }

    if (_timer->SR & TIM_SR_CC1IF) {
        _timer->SR &= ~TIM_SR_CC1IF;

        if (current_line >= PAL_ACTIVE_START && current_line < PAL_ACTIVE_END) {
            uint16_t row = (current_line - PAL_ACTIVE_START) >> 1;

            /* 1. Prepare DMA while timing doesn't matter yet */
            _dma->CCR &= ~DMA_CCR_EN;
            _dma_ctrl->IFCR = _dma_ifcr_mask;
            _dma->CMAR  = (uint32_t)(uintptr_t)fb[row];
            _dma->CNDTR = FB_STRIDE;

            /* 2. Wait for an exact hardware timer tick to cancel interrupt latency */
            while (_timer->CNT < (VIDEO_START + VIDEO_TRIGGER_OFFSET));

            /* 3. Fire DMA at the exact same horizontal position every line */
            _dma->CCR |= DMA_CCR_EN;
        }
    }
}

void pal_tim3_isr(void) {
    pal_tim_isr();
}

void pal_clear(void) {
    memset(fb, 0, sizeof(fb));
}

void set_pixel(int x, int y, int on) {
    if (x < 0 || x >= FB_WIDTH || y < 0 || y >= FB_HEIGHT) return;
    if (on) fb[y][x >> 3] |=  (uint8_t)(0x80U >> (x & 7));
    else    fb[y][x >> 3] &= (uint8_t)~(0x80U >> (x & 7));
}

void pal_draw_hline(int x, int y, int len, int on) {
    for (int i = 0; i < len; i++) {
        set_pixel(x + i, y, on);
    }
}

void pal_draw_vline(int x, int y, int len, int on) {
    for (int i = 0; i < len; i++) {
        set_pixel(x, y + i, on);
    }
}

void drawCharScaled(int x, int y, char c, int scale) {
    if (scale < 1) scale = 1;
    if (c < 32 || c > 126) c = '?';
    const uint8_t *glyph = pal_font5x7[(uint8_t)c - 32];

    for (int col = 0; col < 5; col++) {
        uint8_t bits = glyph[col];
        for (int row = 0; row < 7; row++) {
            int on = (bits >> row) & 1;
            for (int sy = 0; sy < scale; sy++) {
                for (int sx = 0; sx < scale; sx++) {
                    set_pixel(x + col * scale + sx, y + row * scale + sy, on);
                }
            }
        }
    }

    /* Clear 1-column spacing gap after the character */
    for (int row = 0; row < 7 * scale; row++) {
        for (int sx = 0; sx < scale; sx++) {
            set_pixel(x + 5 * scale + sx, y + row, 0);
        }
    }
}

void drawStringScaled(int x, int y, const char *str, int scale) {
    if (!str) return;
    if (scale < 1) scale = 1;
    int start_x = x;
    int step_x  = 6 * scale;
    int step_y  = 8 * scale;

    while (*str) {
        if (*str == '\n') {
            x = start_x;
            y += step_y;
        } else if (*str != '\r') {
            drawCharScaled(x, y, *str, scale);
            x += step_x;
        }
        str++;
    }
}

void drawString(int x, int y, const char *str) {
    drawStringScaled(x, y, str, 1);
}

void draw_glyph(int x, int y, const uint8_t glyph[7], int scale) {
    if (!glyph) return;
    if (scale < 1) scale = 1;
    for (int row = 0; row < 7; row++) {
        for (int col = 0; col < 5; col++) {
            if (glyph[row] & (0x10 >> col)) {
                for (int sy = 0; sy < scale; sy++) {
                    for (int sx = 0; sx < scale; sx++) {
                        set_pixel(x + col * scale + sx, y + row * scale + sy, 1);
                    }
                }
            }
        }
    }
}

void draw_hello(int x, int y, int scale) {
    const uint8_t *word[5] = {glyph_H, glyph_E, glyph_L, glyph_L, glyph_O};
    int step = 6 * scale; /* 5px glyph + 1px space */

    for (int i = 0; i < 5; i++) {
        draw_glyph(x + i * step, y, word[i], scale);
    }
}

/* Filled 7x5 oval notehead centered at (cx, cy) */
static void draw_notehead(int cx, int cy) {
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -3; dx <= 3; dx++) {
            /* Trim the 4 corners for a rounded oval */
            if ((dx == -3 || dx == 3) && (dy == -2 || dy == 2)) continue;
            set_pixel(cx + dx, cy + dy, 1);
        }
    }
}

/* Compact 3x5 '#' or 'b' drawn directly so it doesn't erase staff lines */
static void draw_accidental(int x, int y, char acc) {
    if (acc == '#' || acc == 'S') {
        pal_draw_vline(x + 0, y - 2, 5, 1);
        pal_draw_vline(x + 2, y - 2, 5, 1);
        pal_draw_hline(x - 1, y - 1, 5, 1);
        pal_draw_hline(x - 1, y + 1, 5, 1);
    } else if (acc == 'b') {
        pal_draw_vline(x, y - 3, 6, 1);
        set_pixel(x + 1, y, 1);
        set_pixel(x + 2, y + 1, 1);
        set_pixel(x + 1, y + 2, 1);
    }
}

/* Parses strings like "C4", "F#4", "Bb4", "G5", or "E" (defaults to octave 4)
 * Returns 1 on valid note, 0 on rest/empty ("", "-", NULL) */
static int parse_note(const char *s, int *steps_from_E4, char *acc) {
    if (!s || s[0] == '\0' || s[0] == '-') return 0;

    static const int letter_step[7] = {5, 6, 0, 1, 2, 3, 4}; /* A,B,C,D,E,F,G */
    char c = s[0];
    if (c >= 'a' && c <= 'g') c -= 32; /* To uppercase */
    if (c < 'A' || c > 'G') return 0;

    int idx = 1;
    *acc = 0;
    if (s[idx] == '#' || s[idx] == 'b' || s[idx] == 'S') {
        *acc = s[idx++];
    }

    int octave = 4;
    if (s[idx] >= '0' && s[idx] <= '8') {
        octave = s[idx] - '0';
    }

    /* E4 = octave 4, step 2 -> index 30 (bottom line of treble staff) */
    *steps_from_E4 = (octave * 7 + letter_step[c - 'A']) - 30;
    return 1;
}

void drawMusicSheetN(int x, int y, const char **notes, int count) {
    int staff_bottom = y + 4 * SHEET_GAP;

    /* 1. Clear bounding box safely */
    for (int cy = y - 36; cy <= y + 46; cy++) {
        for (int cx = x; cx < x + SHEET_WIDTH; cx++) {
            set_pixel(cx, cy, 0);
        }
    }

    /* 2. Draw 5 staff lines + left/right barlines */
    for (int line = 0; line < 5; line++) {
        pal_draw_hline(x, y + line * SHEET_GAP, SHEET_WIDTH, 1);
    }
    pal_draw_vline(x, y, 4 * SHEET_GAP + 1, 1);
    pal_draw_vline(x + SHEET_WIDTH - 1, y, 4 * SHEET_GAP + 1, 1);

    if (!notes || count <= 0) return;

    int margin = 12;
    int usable_w = SHEET_WIDTH - (margin * 2);
    int spacing = usable_w / count;

    for (int i = 0; i < count; i++) {
        int nx = x + margin + spacing * i + (spacing / 2);
        int steps = 0;
        char acc = 0;

        if (parse_note(notes[i], &steps, &acc)) {
            int ny = staff_bottom - steps * (SHEET_GAP / 2);

            for (int l = -2; l >= steps; l -= 2) {
                pal_draw_hline(nx - 6, staff_bottom - l * (SHEET_GAP / 2), 13, 1);
            }
            for (int l = 10; l <= steps; l += 2) {
                pal_draw_hline(nx - 6, staff_bottom - l * (SHEET_GAP / 2), 13, 1);
            }

            draw_notehead(nx, ny);
            if (acc) draw_accidental(nx - 8, ny, acc);

            if (steps < 4) {
                pal_draw_vline(nx + 3, ny - 14, 14, 1);
            } else {
                pal_draw_vline(nx - 3, ny, 14, 1);
            }

            int len = (int)strlen(notes[i]);
            drawString(nx - (len * 6) / 2, staff_bottom + 14, notes[i]);
        }
    }
}

void drawMusicSheet(int x, int y, const char **notes) {
    drawMusicSheetN(x, y, notes, SHEET_NOTES);
}
