
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MY_FLOAT_EXP_BIAS 127
#define MASK8 0b11111111
#define MASK24 0b11111111111111111111111

#define F(x) f_from_float(x)

typedef uint32_t my_float;

my_float f_add(my_float a, my_float b);
static inline my_float f_neg(my_float a);
static inline my_float f_sub(my_float a, my_float b);
static inline my_float f_double(my_float a);
my_float f_from_float(float a);
static float f_to_float(my_float a);
static inline uint8_t  f_sign(my_float a);
static inline uint8_t  f_exponent(my_float a);
static inline uint32_t f_magnitude(my_float a);
static inline my_float f_build(uint8_t sign, uint32_t magnitude, uint8_t exponent);
static inline uint8_t f_is_less_than_4(my_float a);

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
		printf("expResult >= 255");
        return f_build(sign, 0, 255);
    }

    if (expResult <= 0) {
		printf("expResult <= 0");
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

float absf(float f) {
	return f > 0.0 ? f : -f;
}

int test_conversion(float f) {
	float res = f_to_float(f_from_float(f));
	if(absf(res - f) > 0.001) {
		printf("Conversion assertion failed: f=%f, c=%f\n", f, res);
		return 0;
	}
	return 1;
}

int test_addition(float a, float b) {
	float res = f_to_float(f_add(f_from_float(a), f_from_float(b)));
	if(absf(res - (a + b)) > 0.001) {
		printf("Addition assertion failed: a=%f, b=%f, expected=%f, got=%f\n", a, b, a+b, res);
		return 0;
	}
	return 1;
}

int test_mult(float a, float b) {
	float res = f_to_float(f_mult(f_from_float(a), f_from_float(b)));
	if(absf(res - (a * b)) > 0.001) {
		printf("Multiplication assertion failed: a=%f, b=%f, expected=%f, got=%f\n", a, b, a+b, res);
		return 0;
	}
	return 1;
}

int test_double(float a) {
	float res = f_to_float(f_double(f_from_float(a)));
	if(absf(res - (2 * a)) > 0.001) {
		printf("Double assertion failed: a=%f, expected=%f, got=%f\n", a, 2 * a, res);
		return 0;
	}
	return 1;
}

int test_less_than_4(float a) {
	uint8_t c = f_is_less_than_4(f_from_float(a));
	if(c != (a < 4.0)) {
		printf("Less than 4 assertion failed: a=%f, expected=%d, got=%d\n", a, c, a < 4.0);
		return 0;
	}
	return 1;
}

int main() {
	srand(time(NULL));

	printf("Starting tests.\n");

	int test_n = 1000000;

	int success = 1;
	for (int i = 0; i < test_n; i++) {
		float a = (((float)rand()) / (float)RAND_MAX) * 10.0 - 5.0;
		float b = (((float)rand()) / (float)RAND_MAX) * 10.0 - 5.0;
		
		success &= test_conversion(a);
		success &= test_addition(a, b);
		success &= test_mult(a, b);
		success &= test_double(a);
		success &= test_less_than_4(a);

		if(success == 0) {
			printf("Failed at least one test.\n");
			break;
		}
	}
	
	if(success) {
		printf("All tests passed!\n");
	}

	return 0;
}

// for(int i = 0; i < 100; i++) {
// 	float f = (((float)rand()) / (float)RAND_MAX) * 8.0;
// 	my_float bits = f_from_float(f);

// 	if(f_is_less_than_4(bits) != (f < 4.0)) {
// 		printf("%f = (%d)\t", f, f_exponent(bits) - MY_FLOAT_EXP_BIAS);
// 		print_bits3(bits);
// 		printf("\n");
// 	}
// }

// void print_bits(uint32_t n) {
// 	for (int i = 31; i >= 0; i--) {
// 		printf("%d", (n & (1 << i)) > 0 ? 1 : 0);
// 		if(i % 8 == 0)
// 			printf(" ");
// 	}
// }

// void print_bits2(uint32_t n) {
// 	for (int i = 31; i >= 0; i--) {
// 		printf("%d", (n & (1 << i)) > 0 ? 1 : 0);
// 		if(i == 31 || i == 23)
// 			printf(" ");
// 	}
// }

// void print_bits3(uint32_t n) {
// 	for (int i = 31; i >= 0; i--) {
// 		printf("%d", (n & (1 << i)) > 0 ? 1 : 0);
// 		if(i == 31 || i == 8)
// 			printf(" ");
// 	}
// }

// void test_conversion2(float f) {
// 	uint32_t my = f_from_float(f);
// 	uint32_t correct = f_from_float_correct(f);

// 	if(my != correct) {
// 		printf("The float we want to convert\n");
// 		print_bits2(*(uint32_t*) &f);
// 		printf("\n");

// 		printf("The correct conversion\n");
// 		print_bits3(correct);
// 		printf("\n");

// 		printf("The result of conversion\n");
// 		print_bits3(my);
// 		printf("\n\n");
// 	}
// }

// void test_conversion3(float f) {
// 	uint32_t a = f_from_float(f);
// 	float my = f_to_float(a);
// 	float correct = f_to_float_correct(a);

// 	// printf("f: %f     my: %f    correct: %f\n", f, my, correct);

// 	if(fabsf(my - correct) > 0.0001 || fabsf(f - my) > 0.0001) {
// 		printf("The float we want to convert\n");
// 		print_bits2(*(uint32_t*) &f);
// 		printf("\n");

// 		printf("The correct conversion\n");
// 		print_bits3(correct);
// 		printf("\n");

// 		printf("The result of conversion\n");
// 		print_bits3(my);
// 		printf("\n\n");
// 	}
// }
