#ifndef FRACTAL_FXPT_H
#define FRACTAL_FXPT_H

#include <stdint.h>

#define MY_FXPT_INT_PART 8
#define MY_FXPT_FRAC_PART 24
#define FXPT_1 0x01000000 // (1 = 0000 0001. 0000 0000 ...)
#define FXPT_2 0x02000000 // (2 = 0000 0010. 0000 0000 ...)

//! Definition of our fixed point format 
typedef uint32_t fxpt_8_24; // Q8.24

//! Providing API for my fixed point format
fxpt_8_24 fxpt_add(fxpt_8_24 a, fxpt_8_24 b);
fxpt_8_24 fxpt_mult(fxpt_8_24 a, fxpt_8_24 b);
static inline fxpt_8_24 fxpt_sub(fxpt_8_24 a, fxpt_8_24 b);
fxpt_8_24 fxpt_from_float(float a);
static float fxpt_to_float(fxpt_8_24 a);

static inline uint8_t fxpt_intPart(fxpt_8_24 a);
static inline uint32_t fxpt_fracPart(fxpt_8_24 a);
static inline fxpt_8_24 fxpt_build(uint8_t intPart, uint32_t fracPart);
static inline uint8_t  fxpt_is_less_than_4(fxpt_8_24 a);

//! Colour type (5-bit red, 6-bit green, 5-bit blue)
typedef uint16_t rgb565;


//! \brief Pointer to fractal point calculation function
typedef uint16_t (*calc_frac_point_p)(float cx, float cy, uint16_t n_max);
typedef uint16_t (*calc_frac_point_p_fxpt)(fxpt_8_24 cx, fxpt_8_24 cy, uint16_t n_max);

uint16_t calc_mandelbrot_point_soft(float cx, float cy, uint16_t n_max);
uint16_t calc_mandelbrot_point_soft_fxpt(fxpt_8_24 cx, fxpt_8_24 cy, uint16_t n_max);

//! Pointer to function mapping iteration to colour value
typedef rgb565 (*iter_to_colour_p)(uint16_t iter, uint16_t n_max);

rgb565 iter_to_bw(uint16_t iter, uint16_t n_max);
rgb565 iter_to_grayscale(uint16_t iter, uint16_t n_max);
rgb565 iter_to_colour(uint16_t iter, uint16_t n_max);

void draw_fractal(rgb565 *fbuf, int width, int height,
                    calc_frac_point_p cfp_p, iter_to_colour_p i2c_p,
                    float cx_0, float cy_0, float delta, uint16_t n_max);

void draw_fractal_fxpt(rgb565 *fbuf, int width, int height,
                  calc_frac_point_p_fxpt cfp_p, iter_to_colour_p i2c_p,
                  float cx_0, float cy_0, float delta, uint16_t n_max);
                  
#endif // FRACTAL_FXPT_H
