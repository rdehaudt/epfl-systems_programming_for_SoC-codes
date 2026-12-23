#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>


#define MY_FXPT_INT_PART 8
#define MY_FXPT_FRAC_PART 24
#define FXPT_1 0x01000000 // (1 = 0000 0001. 0000 ...)
#define FXPT_2 0x02000000 // (2 = 0000 0010. 0000 0000 ...)

//! Debug functions used to print the current value of our variables, in 32-bit format
void print_bits(uint32_t n) {
    for (int i = 31; i >= 0; i--) {
   		printf("%d", (n & (1 << i)) > 0 ? 1 : 0);
       		if(i % 8 == 0)
 			printf(" ");
	}
  printf("\n");
}

void print_bits2(const char* title, uint32_t n) {
  printf("%s", title);
    for (int i = 31; i >= 0; i--) {
   		printf("%d", (n & (1 << i)) > 0 ? 1 : 0);
       		if(i % 8 == 0)
 			printf(" ");
	}
  printf("\n");
}

//! Definition of our fixed point format 
typedef uint32_t fxpt_8_24; // Q8.24

//! Providing API for our fixed point format
fxpt_8_24 fxpt_add(fxpt_8_24 a, fxpt_8_24 b);
fxpt_8_24 fxpt_mult(fxpt_8_24 a, fxpt_8_24 b);
static inline fxpt_8_24 fxpt_sub(fxpt_8_24 a, fxpt_8_24 b);
fxpt_8_24 fxpt_from_float(float a);
static float fxpt_to_float(fxpt_8_24 a);

static inline uint8_t fxpt_intPart(fxpt_8_24 a);
static inline uint32_t fxpt_fracPart(fxpt_8_24 a);
static inline fxpt_8_24 fxpt_build(uint8_t intPart, uint32_t fracPart);
static inline uint8_t  fxpt_is_less_than_4(fxpt_8_24 a);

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
  uint32_t resFracPart = (resNormalMult & 0xffffff);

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

float absf(float f) {
	return f > 0.0 ? f : -f;
}

int test_conversion(float f) {
	float res = fxpt_to_float(fxpt_from_float(f));
	if(absf(res - f) > 0.001) {
		printf("Conversion assertion failed: f=%f, c=%f\n", f, res);
		return 0;
	}
	return 1;
}

int test_addition(float a, float b) {
	float res = fxpt_to_float(fxpt_add(fxpt_from_float(a), fxpt_from_float(b)));
	if(absf(res - (a + b)) > 0.001) {
		printf("Addition assertion failed: a=%f, b=%f, expected=%f, got=%f\n", a, b, a+b, res);
		return 0;
	}
	return 1;
}

int test_mult(float a, float b) {
	float res = fxpt_to_float(fxpt_mult(fxpt_from_float(a), fxpt_from_float(b)));
	if(absf(res - (a * b)) > 0.001) {
		printf("Multiplication assertion failed: a=%f, b=%f, expected=%f, got=%f\n", a, b, a*b, res);
		return 0;
	}
	return 1;
}

int test_less_than_4(float a) {
	uint8_t c = fxpt_is_less_than_4(fxpt_from_float(a));
	if(c != (a < 4.0)) {
		printf("Less than 4 assertion failed: a=%f, expected=%d, got=%d\n", a, c, a < 4.0);
		return 0;
	}
	return 1;
}

int main() {
	srand(time(NULL));

  float a = -3.5;
  float b = 2.75;
  uint32_t bits1 = fxpt_from_float(a);
  uint32_t bits2 = fxpt_from_float(b);
  
  //printf("%u\n", bits);
  print_bits(bits1);
  print_bits(bits2);
  printf("%f+%f=\n", fxpt_to_float(bits1), fxpt_to_float(bits2));

  uint32_t res = fxpt_add(bits1, bits2);
  float resf = fxpt_to_float(res);
  
  printf("%f\n", resf);

  // float a = -3.525;
  // uint32_t bits = fxpt_from_float(a);
  // //printf("%u\n", bits);
  // print_bits(bits);
  // printf("%f\n", fxpt_to_float(bits));

  // printf("\n%d\n", (int8_t)(uint8_t)0b11111101);

  if(1)
    return 0;

	printf("Starting tests.\n");

	int test_n = 1000000;

	int success = 1;
	for (int i = 0; i < test_n; i++) {
		float a = (((float)rand()) / (float)RAND_MAX) * 10.0 - 5.0;
		float b = (((float)rand()) / (float)RAND_MAX) * 10.0 - 5.0;
		
		success &= test_conversion(a);
		success &= test_addition(a, b);
		success &= test_mult(a, b);
		success &= test_less_than_4(a);

		if(success == 0) {
			// printf("Failed at least one test.\n");
			// break;
		}
	}
	
	if(success) {
		printf("All tests passed!\n");
	}

	return 0;
}