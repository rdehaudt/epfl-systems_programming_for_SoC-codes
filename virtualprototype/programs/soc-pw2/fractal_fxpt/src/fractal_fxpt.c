#include "fractal_fxpt.h"
#include <swap.h>

//! API implementation
static inline uint8_t fxpt_intPart(fxpt_8_24 a) {
	return (a >> MY_FXPT_FRAC_PART) & 0xff;
}

static inline uint32_t fxpt_fracPart(fxpt_8_24 a) {
	return a & 0xffffff;
}

static inline fxpt_8_24 fxpt_build(uint8_t intPart, uint32_t fracPart) {
  return ((((uint32_t)intPart) << MY_FXPT_FRAC_PART)) | (fracPart & 0xffffff);
}

static inline uint8_t  fxpt_is_less_than_4(fxpt_8_24 a) {
  return fxpt_intPart(a) < 0x04 || (~fxpt_intPart(a) + 1) > (~0x04 + 1);
}


fxpt_8_24 fxpt_add(fxpt_8_24 a, fxpt_8_24 b) {

  uint8_t intPartA = fxpt_intPart(a);
  uint8_t intPartB = fxpt_intPart(b);
  uint32_t fracPartA = fxpt_fracPart(a);
  uint32_t fracPartB = fxpt_fracPart(b);

  // Integer part calculation
  int32_t resIntPartW1 = (int32_t)intPartA + (int32_t)intPartB;
  uint32_t resIntPartW = *(int32_t*)&resIntPartW1;
  uint8_t resIntPart = (uint8_t)resIntPartW;
  
  uint8_t isNegA = (intPartA & 0b10000000) > 0;
  uint8_t isNegB = (intPartB & 0b10000000) > 0;
  uint8_t isNeg = (resIntPart & 0b10000000) > 0;
 
  // Fractional part calculation
  uint32_t resFracPart = (isNegA > 0 ? -fracPartA : fracPartA) + (isNegB > 0 ? -fracPartB : fracPartB);
  
  // Case when overflow could occur due to fractional part addition
  // Case when overflow exists but sign is positive
  if (resFracPart >= (1 << MY_FXPT_FRAC_PART) && !isNeg) {

    // The integer part is not overflowing : we truncate the fractional part to 24 bits, and we add 1 to Integer Part
    if(resIntPart != 127) {  
      resFracPart &= 0xffffff;
      resIntPart++;
      //resFracPart -= 1 << MY_FXPT_FRAC_PART;

      // The Integer part is also overflowing, the output is then set to all ones
    } else if (resIntPart == 127) {
      return 0xffffffff;
    }

    // Case when overflow exists and sign is negative
  } else if (resFracPart >= (1 << MY_FXPT_FRAC_PART) && isNeg) {

    // If the Integer part is < 0 but the fractional part is > 0, ve need to incrementthe integer part
    if ((resIntPart < 0) && (resFracPart > 0)) {
      resIntPart++;
    }

  }

  //! Building of Final result and return
  return fxpt_build(resIntPart, resFracPart);

}

//! Use of 2's complement for substraction (a - b = a + ~b + 1)
static inline fxpt_8_24 fxpt_sub(fxpt_8_24 a, fxpt_8_24 b) {
	return fxpt_add(a, fxpt_add(~b, FXPT_1)); // FXPT_1 number 1 represented in Q8.24
}

//! \brief Function that realizes the multiplication between two fixed-point numbers. The principle is following : 
// We are doing the multiplication of operands as simple 64-bits integers. Then, we are calculating the scaling factor of the two 
// operands, i.e. the number of relevant bits in fractional part (e.g. a = 3.25 = 325*(1/100) so scaling factor = 100).
// Finally, we divide our integer multiplication by the product of the two scaling factors to recover the result.
// (e.g. 3.25*4.5 = (325*45)/1000 = 14.625) 
fxpt_8_24 fxpt_mult(fxpt_8_24 a, fxpt_8_24 b) {

  uint8_t intPartA = fxpt_intPart(a);
  uint8_t intPartB = fxpt_intPart(b);
  uint32_t fracPartA = fxpt_fracPart(a);
  uint32_t fracPartB = fxpt_fracPart(b);

  int64_t resNormalMult;

  //! Multiply the two operands as normal integers
  int64_t normalMult = (int64_t)a * (int64_t)b;

  //! Calculating the scaling factors of the two operands (number of relevant fractional bits)
  int scalingFactorA = 0;
  int scalingFactorB = 0;
  
  uint32_t temp = fracPartA;
  while (!(temp & 0b1)) {
    temp >>= 1;
    scalingFactorA++;
  }
  scalingFactorA = MY_FXPT_FRAC_PART - scalingFactorA;

  temp = fracPartB;
  while (!(temp & 0b1)) {
    temp >>= 1;
    scalingFactorB++;
  }
  scalingFactorA = MY_FXPT_FRAC_PART - scalingFactorB;

  //! Scaling the "normal integer multiplication" into a Q8.24 by applying the scaling factors product
  resNormalMult = normalMult >> ((1 << scalingFactorA) * (1 << scalingFactorB));

  //!Recovering Integer and fractional parts
  resNormalMult = (uint32_t)resNormalMult;
  uint8_t resIntPart = (uint8_t) ((resNormalMult >> MY_FXPT_FRAC_PART) & 0xff);
  uint32_t resFracPart = (uint32_t) (resNormalMult & 0xffffff);

  //! Building final result
  return fxpt_build(resIntPart, resFracPart);
}

fxpt_8_24 fxpt_from_float(float a) {

  if (a == 0) return 0;

  float a2 = a;
  if(a2 < 0.0) {
    a2 *= -1.0;
  }
  a2 *= (1 << MY_FXPT_FRAC_PART);
  uint32_t resFracPart = (uint32_t) a2;
  int resIntPart = (int) a;

  fxpt_8_24 res = fxpt_build(*(uint8_t*) &resIntPart, resFracPart);
  return res;
}

static float fxpt_to_float(fxpt_8_24 a) {
  
  if(a == 0) return 0;

	uint8_t intPart = fxpt_intPart(a);
  uint32_t fracPart = fxpt_fracPart(a);
  float floatFrac = ((float)fracPart) / (float)(1 << MY_FXPT_FRAC_PART);
  float floatInteger = (float)(*(int8_t*) &intPart);

  if(floatInteger < 0) {
    floatFrac*=-1;
  }

  return floatInteger + floatFrac;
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

uint16_t calc_mandelbrot_point_soft_fxpt(fxpt_8_24 cx, fxpt_8_24 cy, uint16_t n_max) {
  fxpt_8_24 x = cx;
  fxpt_8_24 y = cy;
  uint16_t n = 0;
  fxpt_8_24 xx, yy, two_xy;
  do {
    xx = fxpt_mult(x, x);
    yy = fxpt_mult(y, y);
    two_xy = fxpt_mult(FXPT_2, fxpt_mult(x, y));

    x = fxpt_add(fxpt_sub(xx, yy), cx);
    y = fxpt_add(two_xy, cy);
    ++n;
  } while (fxpt_is_less_than_4(fxpt_add(xx, yy)) && (n < n_max) );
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

void draw_fractal_fxpt(rgb565 *fbuf, int width, int height,
                  calc_frac_point_p_fxpt cfp_p, iter_to_colour_p i2c_p,
                  float cx_0, float cy_0, float delta, uint16_t n_max) {
  rgb565 *pixel = fbuf;
  fxpt_8_24 cx_0f = fxpt_from_float(cx_0);
  fxpt_8_24 cy = fxpt_from_float(cy_0);
  fxpt_8_24 delta_f = fxpt_from_float(delta);
  for (int k = 0; k < height; ++k) {
    fxpt_8_24 cx = cx_0f;
    for(int i = 0; i < width; ++i) {
      uint16_t n_iter = (*cfp_p)(cx, cy, n_max);
      rgb565 colour = (*i2c_p)(n_iter, n_max);
      *(pixel++) = colour;
      cx = fxpt_add(cx, delta_f);
    }
    cy = fxpt_add(cy, delta_f);
  }
}
