#ifndef  __LED_H__
#define __LED_H__

#include "gpio.h"

#define LED_R_PORT GPIOB
#define LED_R_PIN  GPIO_PIN_12
#define LED_G_PORT GPIOB
#define LED_G_PIN  GPIO_PIN_11

void LED_R_TOGGLE(void);
void LED_G_TOGGLE(void);
void LED_R_ON(void);
void LED_G_ON(void);
void LED_R_OFF(void);
void LED_G_OFF(void);

#endif


