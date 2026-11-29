#include "led.h"
#include "gpio.h"

void LED_R_TOGGLE(void)
{
  HAL_GPIO_TogglePin(LED_R_PORT,LED_R_PIN);
}

void LED_G_TOGGLE(void)
{
  HAL_GPIO_TogglePin(LED_G_PORT,LED_G_PIN);
}

void LED_R_ON(void)
{
  HAL_GPIO_WritePin(LED_R_PORT,LED_R_PIN,GPIO_PIN_SET);
}

void LED_G_ON(void)
{
  HAL_GPIO_WritePin(LED_G_PORT,LED_G_PIN,GPIO_PIN_SET);
}

void LED_R_OFF(void)
{
  HAL_GPIO_WritePin(LED_R_PORT,LED_R_PIN,GPIO_PIN_RESET);
}

void LED_G_OFF(void)
{
  HAL_GPIO_WritePin(LED_G_PORT,LED_G_PIN,GPIO_PIN_RESET);
}

