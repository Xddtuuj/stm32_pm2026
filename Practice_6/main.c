#include <stdint.h>
#include "stm32f10x.h"

//БИБЛИОТЕКА UART
void UART_Init(void) {
    // 1. Включаем такт порта A и USART1
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN;

    // 2. Настройка PA9 (TX)
    // Биты 4-7 в CRH
    GPIOA->CRH &= ~(0xFU << 4);
    GPIOA->CRH |= (0xBU << 4); 

    // 3. Настройка PA10 (RX)
    // Биты 8-11 в CRH
    GPIOA->CRH &= ~(0xFU << 8);
    GPIOA->CRH |= (0x8U << 8);
    GPIOA->ODR |= (1U << 10); // Включаем подтягивающий резистор

    // 4. Настройка скорости (9600 при частоте 72 МГц)
    // Формула: 72000000 / (16 * 9600) = 468.75
    // Целая часть 468 (0x1D4), дробная 0.75 * 16 = 12 (0xC) -> 0x1D4C
    USART1->BRR = 0x1D4C;

    USART1->CR1 |= USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

void UART_Write(uint8_t data) {
    while (!(USART1->SR & USART_SR_TXE));
    USART1->DR = data;
}

uint8_t UART_Read(void) {
    while (!(USART1->SR & USART_SR_RXNE));
    return USART1->DR;
}

// Функция для вывода строки
void UART_Print(const char* str) {
    while (*str) {
        UART_Write(*str++);
    }
}

// Вспомогательная функция для вывода числа
void UART_PrintInt(int32_t num) {
    char buf[12];
    int i = 0;
    if (num == 0) {
        UART_Write('0');
        return;
    }
    if (num < 0) {
        UART_Write('-');
        num = -num;
    }
    while (num > 0) {
        buf[i++] = (num % 10) + '0';
        num /= 10;
    }
    while (i > 0) {
        UART_Write(buf[--i]);
    }
}

//КАЛЬКУЛЯТОР
int main(void) {
    UART_Init();
    
    UART_Print("\r\nUART Calculator READY\r\n");
    UART_Print("Type an expression and press Enter (for example 5+3=):\r\n");

    int32_t num1 = 0, num2 = 0;
    char op = 0;
    uint8_t state = 0; // 0 - вводим первое число, 1 - вводим оператор, 2 - вводим второе число

    while (1) {
        uint8_t c = UART_Read();
        
        // Отправляем введенный символ обратно в терминал
        UART_Write(c); 

        if (c >= '0' && c <= '9') {
            if (state == 0) {
                num1 = num1 * 10 + (c - '0');
            } else if (state == 2) {
                num2 = num2 * 10 + (c - '0');
            }
        } 
        else if (c == '+' || c == '-' || c == '*' || c == '/') {
            op = c;
            state = 2; // Переключаемся на ввод второго числа
        } 
        else if (c == '\r' || c == '\n') {
            if (op != 0) { // Если оператор был введен
                int32_t res = 0;
                if (op == '+') res = num1 + num2;
                else if (op == '-') res = num1 - num2;
                else if (op == '*') res = num1 * num2;
                else if (op == '/') {
                    if (num2 != 0) res = num1 / num2;
                    else {
                        UART_Print("\r\nError: Division by zero!\r\n");
                        num1 = 0; num2 = 0; op = 0; state = 0;
                        continue;
                    }
                }
                
                UART_Print("\r\nResult: ");
                UART_PrintInt(res);
                UART_Print("\r\n> ");
            }
            // Сброс для следующего вычисления
            num1 = 0; num2 = 0; op = 0; state = 0;
        }
    }
}