#include <stdint.h>
#include <stdbool.h>

/* Parámetros de radiofrecuencia y motores */
#define SYNC_BYTE       0xA5U
#define VEL_ATAQUE      850U   /* Velocidad adelante/atrás (0 a 999) */
#define VEL_GIRO        700U   /* Velocidad de giro sobre su eje (0 a 999) */
#define FAILSAFE_MS     250U   /* Freno automático si se pierde la señal RF */

/* Definición directa de registros STM32F407VG (sin depender de headers externos) */
typedef struct {
    volatile uint32_t CR;
    volatile uint32_t PLLCFGR;
    volatile uint32_t CFGR;
    volatile uint32_t CIR;
    volatile uint32_t RESERVED0[8];
    volatile uint32_t AHB1ENR;
    volatile uint32_t AHB2ENR;
    volatile uint32_t AHB3ENR;
    volatile uint32_t RESERVED1;
    volatile uint32_t APB1ENR;
    volatile uint32_t APB2ENR;
} RCC_Reg_t;

typedef struct {
    volatile uint32_t CR;
    volatile uint32_t CSR;
} PWR_Reg_t;

typedef struct {
    volatile uint32_t ACR;
} FLASH_Reg_t;

typedef struct {
    volatile uint32_t MODER;
    volatile uint32_t OTYPER;
    volatile uint32_t OSPEEDR;
    volatile uint32_t PUPDR;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t LCKR;
    volatile uint32_t AFRL;
    volatile uint32_t AFRH;
} GPIO_Reg_t;

typedef struct {
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t SMCR;
    volatile uint32_t DIER;
    volatile uint32_t SR;
    volatile uint32_t EGR;
    volatile uint32_t CCMR1;
    volatile uint32_t CCMR2;
    volatile uint32_t CCER;
    volatile uint32_t CNT;
    volatile uint32_t PSC;
    volatile uint32_t ARR;
    volatile uint32_t RCR;
    volatile uint32_t CCR1;
    volatile uint32_t CCR2;
    volatile uint32_t CCR3;
    volatile uint32_t CCR4;
} TIM_Reg_t;

typedef struct {
    volatile uint32_t CTRL;
    volatile uint32_t LOAD;
    volatile uint32_t VAL;
    volatile uint32_t CALIB;
} SysTick_Reg_t;

#define RCC     ((RCC_Reg_t *)     0x40023800UL)
#define PWR     ((PWR_Reg_t *)     0x40007000UL)
#define FLASH   ((FLASH_Reg_t *)   0x40023C00UL)
#define GPIOB   ((GPIO_Reg_t *)    0x40020400UL)
#define GPIOD   ((GPIO_Reg_t *)    0x40020C00UL)
#define TIM2    ((TIM_Reg_t *)     0x40000000UL)
#define TIM4    ((TIM_Reg_t *)     0x40000800UL)
#define SYSTICK ((SysTick_Reg_t *) 0xE000E010UL)

typedef enum {
    RF_PREAMBLE = 0,
    RF_DATA
} RF_State_t;

volatile uint32_t ms_ticks = 0;

void __attribute__((weak)) SystemInit(void) {}

void SysTick_Handler(void) {
    ms_ticks++;
}

static void SystemClock_Config_168MHz(void);
static void Perifericos_Init(void);
static void Motores_Control(uint16_t m1_adel, uint16_t m1_atras, uint16_t m2_adel, uint16_t m2_atras);
static void Ejecutar_Movimiento(uint8_t cmd);

int main(void) {
    SystemClock_Config_168MHz();
    Perifericos_Init();

    RF_State_t rf_state = RF_PREAMBLE;
    uint8_t  preamble_edges = 0;
    uint8_t  half_bit_accum = 0;
    uint8_t  bit_idx = 0;
    uint8_t  byte_idx = 0;
    uint8_t  rx_bytes[3] = {0};

    uint8_t  ultimo_comando = 'X';
    uint32_t tiempo_ultimo_paquete = 0;
    uint8_t  estado_anterior = (GPIOB->IDR & (1U << 0U)) ? 1U : 0U;

    Motores_Control(0, 0, 0, 0);

    while (1) {
        /* Detección de flancos en PB0 (DATA del receptor XY-MK-5V) */
        uint8_t estado_actual = (GPIOB->IDR & (1U << 0U)) ? 1U : 0U;

        if (estado_actual != estado_anterior) {
            estado_anterior = estado_actual;

            uint32_t dt = TIM2->CNT;
            TIM2->CNT = 0U;

            bool es_1T = (dt >= 300U && dt <= 700U);   /* ~500 us (medio bit) */
            bool es_2T = (dt >= 750U && dt <= 1300U);  /* ~1000 us (bit completo / sync) */

            if (!es_1T && !es_2T) {
                rf_state = RF_PREAMBLE;
                preamble_edges = 0;
            } else if (rf_state == RF_PREAMBLE) {
                if (es_1T) {
                    if (preamble_edges < 30U) preamble_edges++;
                } else if (es_2T && preamble_edges >= 8U) {
                    rf_state = RF_DATA;
                    half_bit_accum = 0;
                    bit_idx = 0;
                    byte_idx = 0;
                    rx_bytes[0] = 0;
                    rx_bytes[1] = 0;
                    rx_bytes[2] = 0;
                } else {
                    preamble_edges = 0;
                }
            } else {
                /* Decodificación Manchester IEEE 802.3 */
                if (half_bit_accum == 0U) {
                    if (es_1T) {
                        rx_bytes[byte_idx] = (uint8_t)((rx_bytes[byte_idx] << 1) | estado_actual);
                        half_bit_accum = 1U;
                        bit_idx++;
                    } else {
                        rf_state = RF_PREAMBLE;
                        preamble_edges = 0;
                    }
                } else {
                    if (es_1T) {
                        half_bit_accum = 0U;
                    } else {
                        rx_bytes[byte_idx] = (uint8_t)((rx_bytes[byte_idx] << 1) | estado_actual);
                        half_bit_accum = 1U;
                        bit_idx++;
                    }
                }

                if (bit_idx >= 8U) {
                    bit_idx = 0;
                    byte_idx++;

                    if (byte_idx >= 3U) {
                        if (rx_bytes[0] == SYNC_BYTE && (uint8_t)(rx_bytes[0] ^ rx_bytes[1]) == rx_bytes[2]) {
                            ultimo_comando = rx_bytes[1];
                            tiempo_ultimo_paquete = ms_ticks;
                        }
                        rf_state = RF_PREAMBLE;
                        preamble_edges = 0;
                    }
                }
            }
        }

        /* Failsafe: frena si pasan más de 250 ms sin paquete válido */
        if ((ms_ticks - tiempo_ultimo_paquete) > FAILSAFE_MS) {
            ultimo_comando = 'X';
        }

        Ejecutar_Movimiento(ultimo_comando);
    }
}

/* Configura el reloj de la STM32F407G-DISC1 a 168 MHz y SysTick cada 1 ms */
static void SystemClock_Config_168MHz(void) {
    RCC->APB1ENR |= (1U << 28U); /* PWREN */
    PWR->CR      |= (1U << 14U); /* VOS Scale 1 */

    RCC->CR |= (1U << 16U);      /* HSEON */
    while (!(RCC->CR & (1U << 17U))) {} /* HSERDY */

    RCC->PLLCFGR = (8U << 0U)   | /* PLLM = 8 */
                   (336U << 6U) | /* PLLN = 336 */
                   (0U << 16U)  | /* PLLP = 2 */
                   (1U << 22U)  | /* PLLSRC = HSE */
                   (7U << 24U);   /* PLLQ = 7 */

    RCC->CR |= (1U << 24U);      /* PLLON */
    while (!(RCC->CR & (1U << 25U))) {} /* PLLRDY */

    FLASH->ACR = (1U << 9U) | (1U << 10U) | (1U << 8U) | 5U; /* ICEN, DCEN, PRFTEN, 5WS */

    RCC->CFGR |= (0U << 4U) | (5U << 10U) | (4U << 13U); /* AHB=/1, APB1=/4, APB2=/2 */
    RCC->CFGR |= 2U; /* SW = PLL */
    while ((RCC->CFGR & (3U << 2U)) != (2U << 2U)) {}

    /* Configurar SysTick cada 1 ms (168 MHz / 168000 = 1000 Hz) */
    SYSTICK->LOAD = 168000UL - 1UL;
    SYSTICK->VAL  = 0UL;
    SYSTICK->CTRL = 7UL; /* CLKSOURCE=1, TICKINT=1, ENABLE=1 */
}

/* Inicializa PB0 (entrada RF), TIM2 (1 us) y TIM4 PWM (PD12..PD15) */
static void Perifericos_Init(void) {
    RCC->AHB1ENR |= (1U << 1U) | (1U << 3U); /* GPIOBEN, GPIODEN */
    RCC->APB1ENR |= (1U << 0U) | (1U << 2U); /* TIM2EN, TIM4EN */

    /* PB0 como entrada flotante (tolerante a 5V) */
    GPIOB->MODER &= ~(3U << 0U);
    GPIOB->PUPDR &= ~(3U << 0U);

    /* PD12, PD13, PD14, PD15 en Función Alternativa AF2 (TIM4_CH1..CH4) */
    GPIOD->MODER &= ~((3U << 24U) | (3U << 26U) | (3U << 28U) | (3U << 30U));
    GPIOD->MODER |=  ((2U << 24U) | (2U << 26U) | (2U << 28U) | (2U << 30U));

    GPIOD->AFRH &= ~((0xFU << 16U) | (0xFU << 20U) | (0xFU << 24U) | (0xFU << 28U));
    GPIOD->AFRH |=  ((2U << 16U)   | (2U << 20U)   | (2U << 24U)   | (2U << 28U));

    /* TIM2: reloj APB1 Timer = 84 MHz / (83 + 1) = 1 MHz (1 tick = 1 us) */
    TIM2->PSC = 83U;
    TIM2->ARR = 0xFFFFFFFFU;
    TIM2->EGR = 1U;
    TIM2->CR1 = 1U;

    /* TIM4: PWM a 1 kHz (resolución 0 a 999) */
    TIM4->PSC   = 83U;
    TIM4->ARR   = 999U;
    TIM4->CCMR1 = (6U << 4U) | (1U << 3U) | (6U << 12U) | (1U << 11U);
    TIM4->CCMR2 = (6U << 4U) | (1U << 3U) | (6U << 12U) | (1U << 11U);
    TIM4->CCER  = (1U << 0U) | (1U << 4U) | (1U << 8U) | (1U << 12U);
    TIM4->CCR1  = 0U;
    TIM4->CCR2  = 0U;
    TIM4->CCR3  = 0U;
    TIM4->CCR4  = 0U;
    TIM4->CR1   = (1U << 7U);
    TIM4->EGR   = 1U;
    TIM4->CR1  |= 1U;
}

static void Motores_Control(uint16_t m1_adel, uint16_t m1_atras, uint16_t m2_adel, uint16_t m2_atras) {
    TIM4->CCR1 = m1_adel;   /* PD12 -> IN1 */
    TIM4->CCR2 = m1_atras;  /* PD13 -> IN2 */
    TIM4->CCR3 = m2_adel;   /* PD14 -> IN3 */
    TIM4->CCR4 = m2_atras;  /* PD15 -> IN4 */
}

static void Ejecutar_Movimiento(uint8_t cmd) {
    switch (cmd) {
        case 'W': /* Adelante */
            Motores_Control(VEL_ATAQUE, 0, VEL_ATAQUE, 0);
            break;
        case 'S': /* Atrás */
            Motores_Control(0, VEL_ATAQUE, 0, VEL_ATAQUE);
            break;
        case 'A': /* Izquierda */
            Motores_Control(0, VEL_GIRO, VEL_GIRO, 0);
            break;
        case 'D': /* Derecha */
            Motores_Control(VEL_GIRO, 0, 0, VEL_GIRO);
            break;
        case 'X': /* Alto */
        default:
            Motores_Control(0, 0, 0, 0);
            break;
    }
}
