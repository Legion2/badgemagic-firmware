#include "leddrv.h"

#define LED_PINCOUNT (23)

volatile int drive_strength;

typedef enum {
	FLOATING,
	LOW,
	HIGH,
} tristate_t;

typedef struct {
	uint32_t *port_buf;
	uint32_t *cfg_buf;
	uint32_t pin;
} pinctrl_t;

__HIGH_CODE
static void gpio_buf_set(pinctrl_t pinctl, tristate_t state)
{
	if (state == FLOATING) {
		*(pinctl.cfg_buf) &= ~pinctl.pin;
	} else {
		if (state == HIGH) 
			*(pinctl.port_buf) |= pinctl.pin;
		else 
			*(pinctl.port_buf) &= ~pinctl.pin;

		*(pinctl.cfg_buf) |= pinctl.pin;
	}
}

void led_setDriveStrength(int is_20mA)
{
	drive_strength = is_20mA;
}

static uint32_t PA_buf;
static uint32_t PB_buf;
static uint32_t PAcfg_buf;
static uint32_t PBcfg_buf;
static uint32_t PA_mask;
static uint32_t PB_mask;

#define GPIO_REG(base, reg) (*(volatile uint32_t *)((base) + (reg)))

// All LED pins float while the levels change, so no LED of the wrong column
// lights up between the two port writes.
__HIGH_CODE
static void gpio_apply_all()
{
	GPIO_REG(BA_PA, GPIO_DIR) &= ~PA_mask;
	GPIO_REG(BA_PB, GPIO_DIR) &= ~PB_mask;

	GPIO_REG(BA_PA, GPIO_OUT) = (GPIO_REG(BA_PA, GPIO_OUT) & ~PA_mask) | (PA_buf & PA_mask);
	GPIO_REG(BA_PB, GPIO_OUT) = (GPIO_REG(BA_PB, GPIO_OUT) & ~PB_mask) | (PB_buf & PB_mask);
	if (drive_strength) {
		GPIO_REG(BA_PA, GPIO_PD_DRV) = (GPIO_REG(BA_PA, GPIO_PD_DRV) & ~PA_mask) | (PAcfg_buf & PA_mask);
		GPIO_REG(BA_PB, GPIO_PD_DRV) = (GPIO_REG(BA_PB, GPIO_PD_DRV) & ~PB_mask) | (PBcfg_buf & PB_mask);
	}

	GPIO_REG(BA_PA, GPIO_DIR) |= PAcfg_buf & PA_mask;
	GPIO_REG(BA_PB, GPIO_DIR) |= PBcfg_buf & PB_mask;
}

#define GPIO_APPLY_ALL() gpio_apply_all()

#define PINCTRL(x, pin) {	\
	&P##x##_buf, 		\
	&P##x##cfg_buf, 	\
	GPIO_Pin_##pin 			\
}

static const pinctrl_t led_pins[LED_PINCOUNT] = {
	PINCTRL(A, 15), // A 
	PINCTRL(B, 18), // B
	PINCTRL(B, 0),  // C
	PINCTRL(B, 7),  // D
	PINCTRL(A, 12), // E
	PINCTRL(A, 10), // F
	PINCTRL(A, 11), // G
	PINCTRL(B, 9),  // H
	PINCTRL(B, 8),  // I
	PINCTRL(B, 15), // J
	PINCTRL(B, 14), // K
	PINCTRL(B, 13), // L
	PINCTRL(B, 12), // M
	PINCTRL(B, 5),  // N
	PINCTRL(A, 4),  // O
	PINCTRL(B, 3),  // P
	PINCTRL(B, 4),  // Q
	PINCTRL(B, 2),  // R
	PINCTRL(B, 1),  // S
#ifdef USBC_VERSION
	PINCTRL(B, 6), // T
#else
	PINCTRL(B, 23), // T
#endif
	PINCTRL(B, 21), // U
	PINCTRL(B, 20), // V
	PINCTRL(B, 19), // W
};

void led_init()
{
	for (int i=0; i<LED_PINCOUNT; i++) {
		if (led_pins[i].port_buf == &PA_buf)
			PA_mask |= led_pins[i].pin;
		else
			PB_mask |= led_pins[i].pin;
	}
}

__HIGH_CODE
void leds_releaseall() {
	for (int i=0; i<LED_PINCOUNT; i++)
		gpio_buf_set(led_pins[i], FLOATING);
	GPIO_APPLY_ALL();
}

__HIGH_CODE
static void led_write2dcol_raw(int dcol, uint32_t val)
{
	// TODO: assert params
	gpio_buf_set(led_pins[dcol], HIGH);
	for (int i=0; i<LED_PINCOUNT; i++) {
		if (i == dcol) continue;
		gpio_buf_set(led_pins[i], (val & 0x01) ? LOW : FLOATING); // danger: floating=0 (led off) or low=1 (led on)
		val >>= 1;
	}
	GPIO_APPLY_ALL();
}

__HIGH_CODE
static uint32_t combine_cols(uint16_t col1_val, uint16_t col2_val) 
{
	uint32_t dval = 0;
	dval |= ((col1_val & 0x01) << (LED_ROWS*2));
	dval |= ((col2_val & 0x01) << (LED_ROWS*2+1));
	for (int i=0; i<LED_ROWS; i++) {
		col1_val >>= 1;
		col2_val >>= 1;

		dval >>= 2;
		dval |= ((col1_val & 0x01) << (LED_ROWS*2));
		dval |= ((col2_val & 0x01) << (LED_ROWS*2+1));
	}
	return dval;
}

__HIGH_CODE
void led_write2dcol(int dcol, uint16_t col1_val, uint16_t col2_val)
{
	// first leds in first two columns are switched
	if (dcol == 0) {
		uint16_t b1 = col1_val & 0x01;
		uint16_t b2 = col2_val & 0x01;
		col1_val = (col1_val & 0xFFFE) | b2;
		col2_val = (col2_val & 0xFFFE) | b1;
	}
	led_write2dcol_raw(dcol, combine_cols(col1_val, col2_val));
}

void led_write2row_raw(int row, int which_half, uint32_t val)
{
	row = row*2 + (which_half != 0);

	gpio_buf_set(led_pins[row], LOW);
	for (int i=0; i<LED_PINCOUNT; i++) {
		if (i == row) continue;
		gpio_buf_set(led_pins[i], (val & 0x01) ? HIGH : FLOATING);
		val >>= 1;
	}
	GPIO_APPLY_ALL();
}
