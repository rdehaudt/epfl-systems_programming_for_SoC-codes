#ifndef FRACTAL_MYFLPT_H
#define FRACTAL_MYFLPT_H

#include <stdint.h>

#define MY_FLOAT_EXP_BIAS 127
#define MASK8 0b11111111
#define MASK24 0b11111111111111111111111

typedef uint32_t my_float;

my_float f_add(my_float a, my_float b);
my_float f_mult(my_float a, my_float b);
static inline my_float f_neg(my_float a);
static inline my_float f_sub(my_float a, my_float b);
static inline my_float f_double(my_float a);
my_float f_from_float(float a);
static float f_to_float(my_float a);

static inline uint8_t  f_sign(my_float a);
static inline uint8_t  f_exponent(my_float a);
static inline uint32_t f_magnitude(my_float a);
static inline my_float f_build(uint8_t sign, uint32_t magnitude, uint8_t exponent);
static inline uint8_t  f_is_less_than_4(my_float a);

//! Colour type (5-bit red, 6-bit green, 5-bit blue)
typedef uint16_t rgb565;

//! \brief Pointer to fractal point calculation function
typedef uint16_t (*calc_frac_point_p)(float cx, float cy, uint16_t n_max);
typedef uint16_t (*calc_frac_point_p_mf)(my_float cx, my_float cy, uint16_t n_max);

uint16_t calc_mandelbrot_point_soft(float cx, float cy, uint16_t n_max);
uint16_t calc_mandelbrot_point_soft_mf(my_float cx, my_float cy, uint16_t n_max);

//! Pointer to function mapping iteration to colour value
typedef rgb565 (*iter_to_colour_p)(uint16_t iter, uint16_t n_max);

rgb565 iter_to_bw(uint16_t iter, uint16_t n_max);
rgb565 iter_to_grayscale(uint16_t iter, uint16_t n_max);
rgb565 iter_to_colour(uint16_t iter, uint16_t n_max);

void draw_fractal(rgb565 *fbuf, int width, int height,
                  calc_frac_point_p cfp_p, iter_to_colour_p i2c_p,
                  float cx_0, float cy_0, float delta, uint16_t n_max);

void draw_fractal_mf(rgb565 *fbuf, int width, int height,
                    calc_frac_point_p_mf cfp_p, iter_to_colour_p i2c_p,
                    float cx_0, float cy_0, float delta, uint16_t n_max);
  
#endif // FRACTAL_MYFLPT_H
