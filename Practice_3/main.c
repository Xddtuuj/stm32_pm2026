#include <stdint.h>
#include "stm32f10x.h"

// Переменная для хранения уровня частоты (от -6 до +6)
// 0 = 1 Гц, +6 = 64 Гц, -6 = 1/64 Гц
int8_t freq_level = 0; 
uint32_t base_delay = 300000; // Базовая задержка (примерно 0.5 сек, подберите под ваш такт)

void delay(uint32_t count) {
    for(volatile uint32_t i = 0; i < count; i++) {
        __NOP();
    }
}

int main(void) {
    // 1. Включаем тактирование портов A и C
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPCEN;

    // 2. Настраиваем PC13 как выход (Push-Pull, 10 MHz)
    GPIOC->CRH = GPIOC->CRH & ~(GPIO_CRH_CNF13 | GPIO_CRH_MODE13) | GPIO_CRH_MODE13_0;

    // 3. Настраиваем PA0 и PA1 как входы с подтяжкой (Input Pull-up)
    // Сбрасываем биты для пинов 0 и 1 в регистре CRL
    GPIOA->CRL = GPIOA->CRL & ~(GPIO_CRL_CNF0 | GPIO_CRL_MODE0 | GPIO_CRL_CNF1 | GPIO_CRL_MODE1);
    // Устанавливаем режим Input Pull-up/down (CNF = 10)
    GPIOA->CRL |= GPIO_CRL_CNF0_1 | GPIO_CRL_CNF1_1;
    
    // Включаем подтягивающие резисторы к питанию (Pull-up) через регистр ODR
    GPIOA->ODR |= GPIO_ODR_ODR0 | GPIO_ODR_ODR1;

    while(1) {
        // --- ОБРАБОТКА КНОПКИ A (Увеличение частоты) ---
        if (!(GPIOA->IDR & GPIO_IDR_IDR0)) { // Если кнопка нажата (пин притянут к земле)
            if (freq_level < 6) { 
                freq_level++; // Увеличиваем частоту
            }
            delay(100000); // Антидребезг
            while(!(GPIOA->IDR & GPIO_IDR_IDR0)); // Ждем отпускания кнопки
        }

        // --- ОБРАБОТКА КНОПКИ C/Down (Уменьшение частоты) ---
        if (!(GPIOA->IDR & GPIO_IDR_IDR1)) { // Если кнопка нажата
            if (freq_level > -6) {
                freq_level--; // Уменьшаем частоту
            }
            delay(100000); // Антидребезг
            while(!(GPIOA->IDR & GPIO_IDR_IDR1)); // Ждем отпускания кнопки
        }

        // --- РАСЧЕТ ТЕКУЩЕЙ ЗАДЕРЖКИ ---
        uint32_t current_delay = base_delay;
        if (freq_level > 0) {
            current_delay = base_delay >> freq_level; // Уменьшаем задержку (частота растет)
        } else if (freq_level < 0) {
            current_delay = base_delay << (-freq_level); // Увеличиваем задержку (частота падает)
        }

        // --- МИГАНИЕ СВЕТОДИОДА ---
        GPIOC->ODR &= ~GPIO_ODR_ODR13; // Включаем светодиод
        delay(current_delay);
        
        GPIOC->ODR |= GPIO_ODR_ODR13;  // Выключаем светодиод
        delay(current_delay);
    }
}