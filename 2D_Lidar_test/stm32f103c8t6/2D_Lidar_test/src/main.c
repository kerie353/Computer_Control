#include <stdint.h>

#include "stm32f1xx_hal.h"

#define LIDAR_BAUD 230400U
#define BRIDGE_BUFFER_SIZE 256U
#define FIRST_START_DELAY_MS 500U
#define START_RETRY_MS 1000U

// The five-wire unit in the supplied host-tool manual requires this command.
// USART2 sends it only to the lidar's optional RX connection on PA2.
static const uint8_t start_command[] = {0x54, 0xA0, 0x04, 0, 0, 0, 0, 0x5E};

void SysTick_Handler(void)
{
    HAL_IncTick();
}

static void check_hal(HAL_StatusTypeDef status)
{
    if (status != HAL_OK) {
        for (;;) {
            __WFI();
        }
    }
}

static void configure_clock(void)
{
    // Prefer the 8 MHz board crystal: SYSCLK/APB2 = 72 MHz, APB1 = 36 MHz.
    RCC_OscInitTypeDef oscillator = {
        .OscillatorType = RCC_OSCILLATORTYPE_HSE,
        .HSEState = RCC_HSE_ON,
        .HSEPredivValue = RCC_HSE_PREDIV_DIV1,
        .PLL = {
            .PLLState = RCC_PLL_ON,
            .PLLSource = RCC_PLLSOURCE_HSE,
            .PLLMUL = RCC_PLL_MUL9,
        },
    };
    if (HAL_RCC_OscConfig(&oscillator) != HAL_OK) {
        // Crystal-less boards can run from HSI / 2 * 16 = 64 MHz.
        oscillator.OscillatorType = RCC_OSCILLATORTYPE_HSI | RCC_OSCILLATORTYPE_HSE;
        oscillator.HSEState = RCC_HSE_OFF;
        oscillator.HSIState = RCC_HSI_ON;
        oscillator.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        oscillator.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
        oscillator.PLL.PLLMUL = RCC_PLL_MUL16;
        check_hal(HAL_RCC_OscConfig(&oscillator));
    }

    RCC_ClkInitTypeDef clock = {
        .ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                     RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2,
        .SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK,
        .AHBCLKDivider = RCC_SYSCLK_DIV1,
        .APB1CLKDivider = RCC_HCLK_DIV2,
        .APB2CLKDivider = RCC_HCLK_DIV1,
    };
    check_hal(HAL_RCC_ClockConfig(&clock, FLASH_LATENCY_2));
}

static void configure_uart(USART_TypeDef *instance, uint32_t mode)
{
    UART_HandleTypeDef uart = {
        .Instance = instance,
        .Init = {
            .BaudRate = LIDAR_BAUD,
            .WordLength = UART_WORDLENGTH_8B,
            .StopBits = UART_STOPBITS_1,
            .Parity = UART_PARITY_NONE,
            .Mode = mode,
            .HwFlowCtl = UART_HWCONTROL_NONE,
            .OverSampling = UART_OVERSAMPLING_16,
        },
    };
    check_hal(HAL_UART_Init(&uart));
}

int main(void)
{
    check_hal(HAL_Init());
    configure_clock();

    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_AFIO_REMAP_USART1_DISABLE();
    __HAL_AFIO_REMAP_USART2_DISABLE();

    GPIO_InitTypeDef pins = {
        .Pin = GPIO_PIN_10,
        .Mode = GPIO_MODE_INPUT,
        .Pull = GPIO_PULLUP,
    };
    HAL_GPIO_Init(GPIOA, &pins);
    configure_uart(USART1, UART_MODE_TX_RX);
    configure_uart(USART2, UART_MODE_TX);

    pins.Pin = GPIO_PIN_9 | GPIO_PIN_2;
    pins.Mode = GPIO_MODE_AF_PP;
    pins.Pull = GPIO_NOPULL;
    pins.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &pins);

    uint8_t buffer[BRIDGE_BUFFER_SIZE];
    uint16_t write_index = 0;
    uint16_t read_index = 0;
    uint32_t last_activity = HAL_GetTick();
    uint32_t retry_delay = FIRST_START_DELAY_MS;
    uint32_t command_index = sizeof(start_command);

    for (;;) {
        uint32_t status = USART1->SR;
        if (status & (USART_SR_RXNE | USART_SR_ORE | USART_SR_FE | USART_SR_NE)) {
            // Reading SR then DR clears receive errors on STM32F1.
            uint8_t byte = (uint8_t)USART1->DR;
            if ((status & USART_SR_RXNE) && !(status & (USART_SR_FE | USART_SR_NE))) {
                uint16_t next = (write_index + 1U) % BRIDGE_BUFFER_SIZE;
                if (next != read_index) {
                    buffer[write_index] = byte;
                    write_index = next;
                }
                last_activity = HAL_GetTick();
                retry_delay = START_RETRY_MS;
            }
        }

        if (write_index != read_index && (USART1->SR & USART_SR_TXE)) {
            USART1->DR = buffer[read_index];
            read_index = (read_index + 1U) % BRIDGE_BUFFER_SIZE;
        }

        uint32_t now = HAL_GetTick();
        if (command_index == sizeof(start_command) && now - last_activity >= retry_delay) {
            command_index = 0;
            last_activity = now;
            retry_delay = START_RETRY_MS;
        }
        if (command_index < sizeof(start_command) && (USART2->SR & USART_SR_TXE)) {
            USART2->DR = start_command[command_index++];
        }
    }
}
