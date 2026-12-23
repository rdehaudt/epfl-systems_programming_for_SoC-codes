#include "fractal_myflpt.h"
#include <swap.h>

static inline uint8_t f_sign(my_float a) {
	return a >> 31;
}

static inline uint8_t f_exponent(my_float a) {
	return a & MASK8;
}

static inline uint32_t f_magnitude(my_float a) {
	return (a >> 8) & MASK24;
}

static inline my_float f_build(uint8_t sign, uint32_t magnitude, uint8_t exponent) {
	return (((uint32_t) sign) << 31) | (magnitude << 8) | exponent;
}

static inline uint8_t f_is_less_than_4(my_float a) {
	return f_sign(a) == 1 || f_exponent(a) <= MY_FLOAT_EXP_BIAS + 2;
}

my_float f_mult(my_float a, my_float b) {
  uint32_t magA = f_magnitude(a);
  uint32_t magB = f_magnitude(b);
  
  if (magA == 0 || magB == 0) {
    return 0;
  }

  int sign = f_sign(a) ^ f_sign(b);
  int expResult = ((int)f_exponent(a) + (int)f_exponent(b)) - MY_FLOAT_EXP_BIAS;

  uint64_t mag_prod = (uint64_t)magA * (uint64_t)magB;

  uint32_t mag;
  if (mag_prod >= ((uint64_t)1 << (23 * 2))) {
    mag = (uint32_t)(mag_prod >> 24);
    expResult++;
  } else {
    mag = (uint32_t)(mag_prod >> 23);
  }

	if((mag & (1 << 22)) == 0) {
		mag <<= 1;
		expResult -= 1;
	}
	
  if (expResult >= 255) {
    return f_build(sign, 0, 255);
  }

  if (expResult <= 0) {
    return 0;
  }

  return f_build(sign, mag & MASK24, (uint8_t)expResult);
}

my_float f_add(my_float a, my_float b) {
	uint32_t magA = f_magnitude(a);
	uint32_t magB = f_magnitude(b);
	uint8_t expA = f_exponent(a);
	uint8_t expB = f_exponent(b);

	if (expA > expB) {
		uint8_t shift = expA - expB;
		magB >>= shift;
	} else if (expB > expA) {
		uint8_t shift = expB - expA;
		magA >>= shift;
		expA = expB;
	}

	int32_t signedMagA = f_sign(a) ? -magA : magA;
	int32_t signedMagB = f_sign(b) ? -magB : magB;

	int32_t magResult = signedMagA + signedMagB;

	int signResult = 0;
	if (magResult < 0) {
		signResult = 1;
		magResult = -magResult;
	}

	uint32_t magFinal = (uint32_t)magResult;
	uint8_t expResult = expA;

	while (magFinal >= (1 << 23)) {
		magFinal >>= 1;
		expResult++;
	}

	while (magFinal > 0 && magFinal < (1 << 22)) {
		magFinal <<= 1;
		if (expResult > 0) expResult--;
		else break;
	}

	if (magFinal == 0) {
		expResult = 0;
		signResult = 0;
	}

	return f_build(signResult, magFinal, expResult);
}

static inline my_float f_neg(my_float a) {
	return a ^ (1 << 31);
}

static inline my_float f_sub(my_float a, my_float b) {
	return f_add(a, f_neg(b));
}

static inline my_float f_double(my_float a) {
	return (a & ~MASK8) | (f_exponent(a) + 1);
}

my_float f_from_float(float a) {
	if(a == 0) return 0;
	uint32_t float_bits = *(uint32_t*)&a;

	uint8_t sign = float_bits >> 31;
	uint32_t magnitude = ((float_bits & MASK24) >> 1) | (1 << 22);
	uint8_t exponent = ((float_bits >> 23) & MASK8) + 1;
	return f_build(sign, magnitude, exponent);
}

float f_to_float(my_float a) {
	if(a == 0) return 0;

	uint8_t sign = f_sign(a);
	uint32_t magnitude = f_magnitude(a);
	uint8_t exponent = f_exponent(a);

	uint32_t constructed_float = (((uint32_t) sign) << 31) | (((uint32_t) (exponent - 1)) << 23) | ((magnitude << 1) & MASK24);

	return *(float*)&constructed_float;
}

//! \brief  Mandelbrot fractal point calculation function
//! \param  cx    x-coordinate
//! \param  cy    y-coordinate
//! \param  n_max maximum number of iterations
//! \return       number of performed iterations at coordinate (cx, cy)
uint16_t calc_mandelbrot_point_soft(float cx, float cy, uint16_t n_max) {
  float x = cx;
  float y = cy;
  uint16_t n = 0;
  float xx, yy, two_xy;
  do {
    xx = x * x;
    yy = y * y;
    two_xy = 2 * x * y;

    x = xx - yy + cx;
    y = two_xy + cy;
    ++n;
  } while (((xx + yy) < 4) && (n < n_max));
  return n;
}

uint16_t calc_mandelbrot_point_soft_mf(my_float cx, my_float cy, uint16_t n_max) {
  my_float x = cx;
  my_float y = cy;
  uint16_t n = 0;
  my_float xx, yy, two_xy;
  do {
    xx = f_mult(x, x);
    yy = f_mult(y, y);
    two_xy = f_double(f_mult(x, y));

    x = f_add(f_sub(xx, yy), cx);
    y = f_add(two_xy, cy);
    ++n;
  } while ( f_is_less_than_4(f_add(xx, yy)) && (n < n_max) );
  return n;
}


//! \brief  Map number of performed iterations to black and white
//! \param  iter  performed number of iterations
//! \param  n_max maximum number of iterations
//! \return       colour
rgb565 iter_to_bw(uint16_t iter, uint16_t n_max) {
  if (iter == n_max) {
    return 0x0000;
  }
  return 0xffff;
}


//! \brief  Map number of performed iterations to grayscale
//! \param  iter  performed number of iterations
//! \param  n_max maximum number of iterations
//! \return       colour
rgb565 iter_to_grayscale(uint16_t iter, uint16_t n_max) {
  if (iter == n_max) {
    return 0x0000;
  }
  uint16_t brightness = iter & 0xf;
  return swap_u16(((brightness << 12) | ((brightness << 7) | brightness<<1)));
}


//! \brief Calculate binary logarithm for unsigned integer argument x
//! \note  For x equal 0, the function returns -1.
int ilog2(unsigned x) {
  if (x == 0) return -1;
  int n = 1;
  if ((x >> 16) == 0) { n += 16; x <<= 16; }
  if ((x >> 24) == 0) { n += 8; x <<= 8; }
  if ((x >> 28) == 0) { n += 4; x <<= 4; }
  if ((x >> 30) == 0) { n += 2; x <<= 2; }
  n -= x >> 31;
  return 31 - n;
}


//! \brief  Map number of performed iterations to a colour
//! \param  iter  performed number of iterations
//! \param  n_max maximum number of iterations
//! \return colour in rgb565 format little Endian (big Endian for openrisc)
rgb565 iter_to_colour(uint16_t iter, uint16_t n_max) {
  if (iter == n_max) {
    return 0x0000;
  }
  uint16_t brightness = (iter&1)<<4|0xF;
  uint16_t r = (iter & (1 << 3)) ? brightness : 0x0;
  uint16_t g = (iter & (1 << 2)) ? brightness : 0x0;
  uint16_t b = (iter & (1 << 1)) ? brightness : 0x0;
  return swap_u16(((r & 0x1f) << 11) | ((g & 0x1f) << 6) | ((b & 0x1f)));
}

rgb565 iter_to_colour1(uint16_t iter, uint16_t n_max) {
  if (iter == n_max) {
    return 0x0000;
  }
  uint16_t brightness = ((iter&0x78)>>2)^0x1F;
  uint16_t r = (iter & (1 << 2)) ? brightness : 0x0;
  uint16_t g = (iter & (1 << 1)) ? brightness : 0x0;
  uint16_t b = (iter & (1 << 0)) ? brightness : 0x0;
  return swap_u16(((r & 0xf) << 12) | ((g & 0xf) << 7) | ((b & 0xf)<<1));
}

//! \brief  Draw fractal into frame buffer
//! \param  width  width of frame buffer
//! \param  height height of frame buffer
//! \param  cfp_p  pointer to fractal function
//! \param  i2c_p  pointer to function mapping number of iterations to colour
//! \param  cx_0   start x-coordinate
//! \param  cy_0   start y-coordinate
//! \param  delta  increment for x- and y-coordinate
//! \param  n_max  maximum number of iterations
void draw_fractal(rgb565 *fbuf, int width, int height,
                  calc_frac_point_p cfp_p, iter_to_colour_p i2c_p,
                  float cx_0, float cy_0, float delta, uint16_t n_max) {
  rgb565 *pixel = fbuf;
  float cy = cy_0;
  for (int k = 0; k < height; ++k) {
    float cx = cx_0;
    for(int i = 0; i < width; ++i) {
      uint16_t n_iter = (*cfp_p)(cx, cy, n_max);
      rgb565 colour = (*i2c_p)(n_iter, n_max);
      *(pixel++) = colour;
      cx += delta;
    }
    cy += delta;
  }
}

void draw_fractal_mf(rgb565 *fbuf, int width, int height,
                  calc_frac_point_p_mf cfp_p, iter_to_colour_p i2c_p,
                  float cx_0, float cy_0, float delta, uint16_t n_max) {
  rgb565 *pixel = fbuf;
  my_float cx_0f = f_from_float(cx_0);
  my_float cy = f_from_float(cy_0);
  my_float delta_f = f_from_float(delta);
  for (int k = 0; k < height; ++k) {
    my_float cx = cx_0f;
    for(int i = 0; i < width; ++i) {
      uint16_t n_iter = (*cfp_p)(cx, cy, n_max);
      rgb565 colour = (*i2c_p)(n_iter, n_max);
      *(pixel++) = colour;
      cx = f_add(cx, delta_f);
    }
    cy = f_add(cy, delta_f);
  }
}
