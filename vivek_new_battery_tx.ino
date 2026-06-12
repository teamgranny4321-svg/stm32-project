/* USER CODE BEGIN Header */
/**
 * Transmitter Node: BRIM04605
 * Platform: STM32L031
 * LoRa @ 433MHz
 * Sensors: 5x Level (PB1,PB3,PB4,PB5,PB6) + 1x Flow (PB7)
 * LoRa Pins: NSS=PA4, RST=PA3, DIO0=PA8
 */
/* USER CODE END Header */

#include "main.h"
#include "LoRa.h"
#include <string.h>
#include <stdio.h>

/* ========== CONFIG — sirf yahan badlo ========== */
#define SENDER_ID     "BRIM04605"   // <-- 04604 se 04605 kiya
#define RECEIVER_ID   "BRIM046"     // Receiver prefix
#define LORA_FREQ     433E6
#define TX_INTERVAL   10000         // ms - har 10 sec mein send
/* =============================================== */

/* GPIO Defines (main.h se match karta hai) */
// Level Sensors
#define level1_Pin       GPIO_PIN_1
#define level1_GPIO_Port GPIOB
#define level2_Pin       GPIO_PIN_3
#define level2_GPIO_Port GPIOB
#define level3_Pin       GPIO_PIN_4
#define level3_GPIO_Port GPIOB
#define level4_Pin       GPIO_PIN_5
#define level4_GPIO_Port GPIOB
#define level5_Pin       GPIO_PIN_6
#define level5_GPIO_Port GPIOB
// Flow Sensor
#define flow_Pin         GPIO_PIN_7
#define flow_GPIO_Port   GPIOB
// LoRa
#define NSS_Pin          GPIO_PIN_4
#define NSS_GPIO_Port    GPIOA
#define RST_Pin          GPIO_PIN_3
#define RST_GPIO_Port    GPIOA
#define DIO0_Pin         GPIO_PIN_8
#define DIO0_GPIO_Port   GPIOA

/* External handles (STM32CubeIDE generated) */
extern SPI_HandleTypeDef hspi1;
extern RTC_HandleTypeDef hrtc;

/* LoRa object */
LoRa_t myLoRa;

/* Variables */
static uint32_t lastTxTime = 0;
volatile uint8_t flowPulseCount = 0;  // flow interrupt se update hoga

/* ============================================================
 * Sensor Read Functions
 * ============================================================ */

/**
 * Level read karo - 5 sensors se bitmask banao
 * Bit 0 = level1 (lowest), Bit 4 = level5 (highest)
 * LOW = sensor triggered (paani hai)
 */
uint8_t readLevelBitmask(void) {
    uint8_t level = 0;

    if (HAL_GPIO_ReadPin(level1_GPIO_Port, level1_Pin) == GPIO_PIN_RESET) level |= (1 << 0);
    if (HAL_GPIO_ReadPin(level2_GPIO_Port, level2_Pin) == GPIO_PIN_RESET) level |= (1 << 1);
    if (HAL_GPIO_ReadPin(level3_GPIO_Port, level3_Pin) == GPIO_PIN_RESET) level |= (1 << 2);
    if (HAL_GPIO_ReadPin(level4_GPIO_Port, level4_Pin) == GPIO_PIN_RESET) level |= (1 << 3);
    if (HAL_GPIO_ReadPin(level5_GPIO_Port, level5_Pin) == GPIO_PIN_RESET) level |= (1 << 4);

    return level;
}

/**
 * Flow sensor status read karo
 * Bit 5 = flow status (1 = flow hai, 0 = flow nahi)
 */
uint8_t readFlowBit(void) {
    if (HAL_GPIO_ReadPin(flow_GPIO_Port, flow_Pin) == GPIO_PIN_RESET)
        return (1 << 5);  // flow active
    return 0;
}

/* ============================================================
 * LoRa Packet Send
 * Format: [1 byte data] + [SENDER_ID string]
 * data = levelBitmask | flowBit  (max 6 bits used)
 * ============================================================ */
void sendPacket(void) {
    uint8_t levelData = readLevelBitmask();
    uint8_t flowData  = readFlowBit();
    int8_t  txData    = (int8_t)(levelData | flowData);

    // Packet: [data byte] [BRIM04605\0]
    uint8_t packet[11];
    packet[0] = (uint8_t)txData;
    memcpy(&packet[1], SENDER_ID, strlen(SENDER_ID) + 1);

    LoRa_transmit(&myLoRa, packet, sizeof(packet), 100);
}

/* ============================================================
 * Setup
 * ============================================================ */
void LoRa_init(void) {
    myLoRa = newLoRa();

    myLoRa.CS_port         = NSS_GPIO_Port;
    myLoRa.CS_pin          = NSS_Pin;
    myLoRa.reset_port      = RST_GPIO_Port;
    myLoRa.reset_pin       = RST_Pin;
    myLoRa.DIO0_port       = DIO0_GPIO_Port;
    myLoRa.DIO0_pin        = DIO0_Pin;
    myLoRa.hSPIx           = &hspi1;

    myLoRa.frequency       = 433;
    myLoRa.spredingFactor  = SF_8;
    myLoRa.bandWidth       = BW_125KHz;
    myLoRa.crcRate         = CR_4_5;
    myLoRa.power           = POWER_20db;
    myLoRa.overCurrentProtection = 120;
    myLoRa.preamble        = 8;

    if (LoRa_init(&myLoRa) != LORA_OK) {
        // Init fail — error handle karo (LED blink etc.)
        Error_Handler();
    }
}

/* ============================================================
 * Main App Loop — main.c ke MX_Init ke baad call karo
 * ============================================================ */
void app_init(void) {
    LoRa_init();
}

void app_loop(void) {
    uint32_t now = HAL_GetTick();

    if ((now - lastTxTime) >= TX_INTERVAL) {
        sendPacket();
        lastTxTime = now;
    }
}

/* ============================================================
 * Flow Sensor Interrupt Handler
 * EXTI4_15_IRQHandler mein HAL_GPIO_EXTI_Callback se call hoga
 * ============================================================ */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    if (GPIO_Pin == flow_Pin) {
        flowPulseCount++;
    }
}