#include <stdint.h>
#include "stm32f10x.h"

// Пины дисплея
#define PIN_DC 1U    // PA1
#define PIN_RES 2U   // PA2
#define PIN_CS 4U    // PA4
#define PIN_SCK 5U   // PA5
#define PIN_MOSI 7U  // PA7

volatile uint8_t counter = 0;       // Счетчик 0-9
volatile uint8_t update_needed = 1; // Флаг обновления экрана

void sys_delay(uint32_t ticks) {
    for (volatile uint32_t i = 0; i < ticks; i++);
}

// Шрифт для цифр 0-9 (каждая цифра 5 байт)
const uint8_t font_digits[10][5] = {
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 7
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}  // 9
};

// --- Инициализация SPI и дисплея ---
void SPI1_Init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN | RCC_APB2ENR_SPI1EN;
    GPIOA->CRL &= ~(0xF0FF0FF0U);
    GPIOA->CRL |= (0x3U << 4) | (0x3U << 8) | (0x3U << 16); // PA1,2,4 - выход
    GPIOA->CRL |= (0xBU << 20) | (0xBU << 28);              // PA5,7 - AF Push-Pull
    GPIOA->ODR |= (1U << PIN_CS) | (1U << PIN_RES);
    
    // Настройка SPI (Mode 3, f/256)
    SPI1->CR1 = SPI_CR1_CPOL | SPI_CR1_CPHA | SPI_CR1_MSTR | 
                SPI_CR1_BR | SPI_CR1_SSM | SPI_CR1_SSI | SPI_CR1_SPE;
}

void SPI1_Write(uint8_t data) {
    while (!(SPI1->SR & SPI_SR_TXE));
    SPI1->DR = data;
    while (!(SPI1->SR & SPI_SR_RXNE)); // Читаем, чтобы не было Overrun
    (void)SPI1->DR;
    while (SPI1->SR & SPI_SR_BSY);
}

void oled_send_cmd(uint8_t cmd) {
    GPIOA->ODR &= ~(1U << PIN_CS);
    GPIOA->ODR &= ~(1U << PIN_DC);
    SPI1_Write(cmd);
    GPIOA->ODR |= (1U << PIN_CS);
}

void oled_send_data(uint8_t data) {
    GPIOA->ODR &= ~(1U << PIN_CS);
    GPIOA->ODR |= (1U << PIN_DC);
    SPI1_Write(data);
    GPIOA->ODR |= (1U << PIN_CS);
}

void oled_setup(void) {
    GPIOA->ODR &= ~(1U << PIN_RES);
    sys_delay(50000);
    GPIOA->ODR |= (1U << PIN_RES);
    sys_delay(50000);
    
    oled_send_cmd(0xAE); // Выкл дисплей
    
    // НАСТРОЙКА ОРИЕНТАЦИИ (если перевернуто - поменяйте 0xA1 на 0xA0, а 0xC8 на 0xC0)
    oled_send_cmd(0xA1); // Segment Remap
    oled_send_cmd(0xC8); // COM Output Scan Direction
    
    oled_send_cmd(0xA8); oled_send_cmd(0x3F); // Multiplex
    oled_send_cmd(0xD3); oled_send_cmd(0x00); // Offset
    oled_send_cmd(0x40);                      // Start line
    oled_send_cmd(0xDA); oled_send_cmd(0x12); // COM pins
    oled_send_cmd(0xA4); oled_send_cmd(0xA6); // Normal display
    oled_send_cmd(0x8D); oled_send_cmd(0x14); // Charge pump
    oled_send_cmd(0xAF); // Вкл дисплей
}

// Очистка всего экрана (заливка нулями)
void clear_screen(void) {
    oled_send_cmd(0x21); oled_send_cmd(0); oled_send_cmd(127);
    oled_send_cmd(0x22); oled_send_cmd(0); oled_send_cmd(7);
    for(int i = 0; i < 128 * 8; i++) {
        oled_send_data(0x00);
    }
}

// Огромная цифра по центру (масштаб 8x8 на каждый пиксель шрифта)
void draw_big_digit(uint8_t num) {
    int start_col = 44; // (128 - 40) / 2 = 44 (центрируем)
    
    for (int i = 0; i < 5; i++) {
        uint8_t font_byte = font_digits[num][i];
        
        for (int page = 0; page < 8; page++) {
            oled_send_cmd(0xB0 + page); // Выбираем страницу
            uint8_t col = start_col + i * 8; // Колонка с учетом масштаба 8
            oled_send_cmd(0x00 | (col & 0x0F));
            oled_send_cmd(0x10 | (col >> 4));
            
            uint8_t data = 0;
            // Берем биты 0-6. Если бит равен 1, закрашиваем весь блок (0xFF)
            if (page < 7 && ((font_byte >> page) & 1)) {
                data = 0xFF;
            }
            
            // Отправляем 8 одинаковых байт, чтобы сделать пиксель шириной 8
            for (int x = 0; x < 8; x++) {
                oled_send_data(data);
            }
        }
    }
}

// --- Настройка таймера TIM2 на 1 секунду ---
void TIM2_Init(void) {
    // Обязательно обновляем системную частоту (72 МГц)!
    SystemCoreClockUpdate(); 
    
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN; // Тактирование TIM2 (APB1)
    
    // 72 000 000 Гц / (7199+1) / (9999+1) = 1 Гц (1 раз в секунду)
    TIM2->PSC = 7199; 
    TIM2->ARR = 9999;
    
    TIM2->DIER |= TIM_DIER_UIE; // Разрешаем прерывание по переполнению
    NVIC_EnableIRQ(TIM2_IRQn);  // Включаем прерывание в контроллере
    TIM2->CR1 |= TIM_CR1_CEN;   // Запускаем таймер
}

// Обработчик прерывания TIM2
void TIM2_IRQHandler(void) {
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR &= ~TIM_SR_UIF; // Сбрасываем флаг
        counter++;
        if (counter > 9) counter = 0; // Счет 0..9
        update_needed = 1; // Разрешаем перерисовку в главном цикле
    }
}

int main(void) {
    SPI1_Init();
    oled_setup();
    TIM2_Init(); // Запускаем таймер

    while (1) {
        if (update_needed) {
            update_needed = 0; 
            clear_screen();         // Очищаем экран от старой цифры
            draw_big_digit(counter); // Рисуем новую
        }
    }
}