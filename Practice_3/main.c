#include <stdint.h>
#include "stm32f10x.h"

static volatile uint32_t milliseconds;
void SysTick_Handler(void) { ++milliseconds; }

int main(void)
{
    // Базовая задержка для 1 Гц (500 мс на полупериод)
    const uint32_t base_half_period = 500; 
    
    // Уровень частоты: 0 = 1Гц, +6 = 64Гц, -6 = 1/64Гц
    int8_t freq_shift = 0; 
    
    uint32_t last_toggle = 0;
    
    // Переменные для кнопки A (PA0)
    uint8_t raw_A_prev = 1, stable_A = 1;
    uint32_t changed_A = 0;

    // Переменные для кнопки C (PA1)
    uint8_t raw_C_prev = 1, stable_C = 1;
    uint32_t changed_C = 0;

    // Включаем тактирование портов A и C
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPCEN;
    
    // Настройка PA0 и PA1 как входы с подтяжкой (Input Pull-up)
    GPIOA->CRL = (GPIOA->CRL & ~0xFFU) | 0x88U; 
    GPIOA->ODR |= (1U << 0) | (1U << 1); // Подтяжка к питанию для PA0 и PA1
    
    // Настройка PC13 как выход (Push-pull)
    GPIOC->CRH = (GPIOC->CRH & ~(0xFU << 20)) | (0x2U << 20);
    GPIOC->BSRR = 1U << 13; // Светодиод выключен (для Blue Pill 1 = выкл)

    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U); // Прерывание каждую 1 мс

    for (;;) {
        uint32_t now = milliseconds;
        
        // --- ОБРАБОТКА КНОПКИ A (PA0) - УВЕЛИЧЕНИЕ ЧАСТОТЫ ---
        uint8_t raw_A = (GPIOA->IDR & (1U << 0)) != 0U;
        if (raw_A != raw_A_prev) { raw_A_prev = raw_A; changed_A = now; }
        
        if (raw_A != stable_A && (uint32_t)(now - changed_A) >= 30U) {
            stable_A = raw_A;
            if (!stable_A) { // Если кнопка нажата
                if (freq_shift < 6) freq_shift++; // Увеличиваем частоту до макс 64 Гц
                last_toggle = now;
            }
        }

        // --- ОБРАБОТКА КНОПКИ C (PA1) - УМЕНЬШЕНИЕ ЧАСТОТЫ ---
        uint8_t raw_C = (GPIOA->IDR & (1U << 1)) != 0U;
        if (raw_C != raw_C_prev) { raw_C_prev = raw_C; changed_C = now; }
        
        if (raw_C != stable_C && (uint32_t)(now - changed_C) >= 30U) {
            stable_C = raw_C;
            if (!stable_C) { // Если кнопка нажата
                if (freq_shift > -6) freq_shift--; // Уменьшаем частоту до мин 1/64 Гц
                last_toggle = now;
            }
        }

        // --- РАСЧЕТ ТЕКУЩЕГО ПОЛУПЕРИОДА ---
        uint32_t current_half_period = base_half_period;
        if (freq_shift > 0) {
            current_half_period = base_half_period >> freq_shift;  // Делим на 2^freq_shift
        } else if (freq_shift < 0) {
            current_half_period = base_half_period << (-freq_shift); // Умножаем на 2^(-freq_shift)
        }

        // --- МИГАНИЕ СВЕТОДИОДА ---
        if ((uint32_t)(now - last_toggle) >= current_half_period) {
            last_toggle = now;
            GPIOC->ODR ^= 1U << 13;
        }
    }
}