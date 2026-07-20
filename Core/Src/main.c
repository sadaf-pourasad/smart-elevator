/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : COMPLETED SMART ELEVATOR - RANDOM SPAWN FLOORS (00-19)
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
#include <stdlib.h> 
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
    STATE_IDLE,
    STATE_MOVING_UP,
    STATE_MOVING_DOWN,
    STATE_DOOR_OPEN,
    STATE_DOOR_CLOSE
} ElevatorState_t;

typedef struct {
    uint8_t id;
    uint8_t current_floor;
    ElevatorState_t state;
    uint32_t target_mask; 
} Elevator_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define NUM_ELEVATORS 3
#define NUM_FLOORS    20 
/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart1;
Elevator_t elevators[NUM_ELEVATORS];
uint8_t elevator_ids[NUM_ELEVATORS] = {0, 1, 2};

// HANDLES DEFINED DIRECTLY TO FIX LINKER CONFLICTS
osMessageQueueId_t requestQueueHandle;
osMutexId_t elevatorMutexHandle;

/* Thread Attributes */
const osThreadAttr_t defaultTask_attributes = { .name = "defaultTask", .stack_size = 128 * 4, .priority = (osPriority_t) osPriorityNormal };
const osThreadAttr_t TaskControl_attributes = { .name = "TaskControl", .stack_size = 128 * 4, .priority = (osPriority_t) osPriorityNormal };
const osThreadAttr_t TaskElevator_attributes = { .name = "TaskElevator", .stack_size = 128 * 4, .priority = (osPriority_t) osPriorityBelowNormal };

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);

void StartDefaultTask(void *argument);
void StartTask02(void *argument);
void StartTask03(void *argument);

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void delay_us(uint32_t us);
void LCD_PulseEnable(void);
void LCD_SendNibble(uint8_t nibble);
void LCD_Send(uint8_t value, uint8_t mode);
void LCD_Cmd(uint8_t cmd);
void LCD_Data(uint8_t data);
void LCD_Init(void);
void LCD_SetCursor(uint8_t row, uint8_t col);
void LCD_Print(const char* str);
void LCD_PrintNum2Digits(int num);
void Update_Proteus_Display(void);

void UART_SendStr(const char *str);
void UART_SendNum(int num);
void Log_Init(int id, int floor);
void Log_Controller(int src, int dest, int id, int cost);
void Log_Elevator(int id, const char* msg, int floor);

void delay_us(uint32_t us) {
    volatile uint32_t count = us * 3; 
    while(count--);
}

void UART_SendStr(const char *str) {
    HAL_UART_Transmit(&huart1, (uint8_t*)str, strlen(str), HAL_MAX_DELAY);
}

void UART_SendNum(int num) {
    char buf[12]; int i = 0;
    if (num == 0) { UART_SendStr("0"); return; }
    if (num < 0) { UART_SendStr("-"); num = -num; }
    while (num > 0 && i < 11) { buf[i++] = (num % 10) + '0'; num /= 10; }
    for (int j = 0; j < i / 2; j++) { char temp = buf[j]; buf[j] = buf[i - 1 - j]; buf[i - 1 - j] = temp; }
    buf[i] = '\0'; UART_SendStr(buf);
}

void Log_Init(int id, int floor) {
    UART_SendStr("[Init] Elevator "); UART_SendNum(id);
    UART_SendStr(" spawned randomly at Floor "); UART_SendNum(floor); UART_SendStr("\r\n");
}

void Log_Controller(int src, int dest, int id, int cost) {
    UART_SendStr("[Controller] Assigned ("); UART_SendNum(src); UART_SendStr("->"); UART_SendNum(dest);
    UART_SendStr(") to Elevator "); UART_SendNum(id);
    UART_SendStr(" (Cost Score: "); UART_SendNum(cost); UART_SendStr(")\r\n");
}

void Log_Elevator(int id, const char* msg, int floor) {
    UART_SendStr("[Elevator "); UART_SendNum(id); UART_SendStr("] ");
    UART_SendStr(msg);
    if (floor >= 0) { UART_SendStr(" Floor: "); UART_SendNum(floor); }
    UART_SendStr("\r\n");
}

void LCD_PulseEnable(void) {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);   
    delay_us(10); 
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET); 
    delay_us(50);
}

void LCD_SendNibble(uint8_t nibble) {
    GPIOB->ODR &= ~(0x0F << 2);          
    GPIOB->ODR |= ((nibble & 0x0F) << 2); 
    LCD_PulseEnable();
}

void LCD_Send(uint8_t value, uint8_t mode) {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, mode); 
    LCD_SendNibble(value >> 4);   
    LCD_SendNibble(value & 0x0F);  
    delay_us(50);
}

void LCD_Cmd(uint8_t cmd) { LCD_Send(cmd, 0); }
void LCD_Data(uint8_t data) { LCD_Send(data, 1); }

void LCD_Init(void) {
    HAL_Delay(50); 
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
    
    LCD_SendNibble(0x03); HAL_Delay(5);
    LCD_SendNibble(0x03); HAL_Delay(1);
    LCD_SendNibble(0x03);
    LCD_SendNibble(0x02); 
    
    LCD_Cmd(0x28); delay_us(50);
    LCD_Cmd(0x0C); delay_us(50);
    LCD_Cmd(0x06); delay_us(50);
    LCD_Cmd(0x01); HAL_Delay(5);
}

void LCD_SetCursor(uint8_t row, uint8_t col) {
    uint8_t address = (row == 0) ? (0x80 + col) : (0xC0 + col);
    LCD_Cmd(address);
}

void LCD_Print(const char* str) {
    while (*str) { LCD_Data(*str++); }
}

void LCD_PrintNum2Digits(int num) {
    if (num >= 10) {
        LCD_Data((num / 10) + '0');
        LCD_Data((num % 10) + '0');
    } else {
        LCD_Data('0'); 
        LCD_Data(num + '0');
    }
}

void Update_Proteus_Display(void) {
    LCD_SetCursor(0, 0);
    LCD_Print("E0:"); LCD_PrintNum2Digits(elevators[0].current_floor);
    LCD_Print("  E1:"); LCD_PrintNum2Digits(elevators[1].current_floor);
    
    LCD_SetCursor(1, 0);
    LCD_Print("E2:"); LCD_PrintNum2Digits(elevators[2].current_floor);
    LCD_Print("   [READY]");
}
/* USER CODE END 0 */

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_USART1_UART_Init();

  // 1. Splash Screen Hardware
  LCD_Init();
  LCD_SetCursor(0, 1);             
  LCD_Print("SMART ELEVATOR");
  LCD_SetCursor(1, 5);             
  LCD_Print("SYSTEM");
  HAL_Delay(3000); 
  
  LCD_Cmd(0x01); 
  HAL_Delay(10);

  osKernelInitialize();

  // ==========================================================================
  // GENERATING RANDOM SPAWN FLOORS (00 TO 19) AT BOOT
  // ==========================================================================
  uint32_t startup_seed = 84321; // Random Initializer
  for(int i = 0; i < NUM_ELEVATORS; i++) {
      startup_seed = startup_seed * 1103515245 + 12345;
      uint8_t random_start_floor = (startup_seed / 65536) % NUM_FLOORS; // Limit dynamically to 0-19
      
      elevators[i].id = i;
      elevators[i].current_floor = random_start_floor; // Storing random value
      elevators[i].state = STATE_IDLE;
      elevators[i].target_mask = 0;
  }
  
  // Instantly push random positions to the LCD layout before starting kernel
  Update_Proteus_Display();

  elevatorMutexHandle = osMutexNew(NULL);
  requestQueueHandle = osMessageQueueNew(16, sizeof(uint16_t), NULL);

  osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);
  osThreadNew(StartTask02, NULL, &TaskControl_attributes);
  
  osThreadNew(StartTask03, &elevator_ids[0], &TaskElevator_attributes);             
  osThreadNew(StartTask03, &elevator_ids[1], &TaskElevator_attributes);             
  osThreadNew(StartTask03, &elevator_ids[2], &TaskElevator_attributes);             

  osKernelStart();
  while (1) {}
}

void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN 5 */
  (void)argument;
  
  UART_SendStr("\r\n--- Smart 20-Floor Elevator System Started ---\r\n");
  for(int i = 0; i < NUM_ELEVATORS; i++) { Log_Init(i, elevators[i].current_floor); }
  
  UART_SendStr("\r\n=========================================\r\n");
  UART_SendStr("   SYSTEM ACTIVE: WAITING FOR INJECTION  \r\n");
  UART_SendStr("   (OR WAIT 7 SECONDS FOR AUTO-START)    \r\n");
  UART_SendStr("=========================================\r\n");
  
  uint32_t rand_seed = 13579;
  uint32_t wait_counter = 0;
  uint8_t scenario_triggered = 0;
  
  for(;;)
  {
    // Fail-safe check
    if (!scenario_triggered && (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET || wait_counter >= 140)) 
    {
        scenario_triggered = 1;
        UART_SendStr("\r\n>>> [LAUNCH] Generating 5 burst calls...\r\n");
        
        uint8_t demo_floors[5] = {7, 14, 8, 2, 4}; 
        
        for(int i = 0; i < 5; i++) {
            uint8_t target = demo_floors[i];
            uint16_t request = (target << 8) | 0; 
            
            UART_SendStr("-> [Burst-Inject] Call Registered for Floor ");
            UART_SendNum(target);
            UART_SendStr("\r\n");
            
            osMessageQueuePut(requestQueueHandle, &request, 0, 0); 
        }
        UART_SendStr("[RTOS] 5 concurrent requests injected successfully!\r\n\r\n");
    }
    
    if (!scenario_triggered) {
        wait_counter++;
    } else {
        Update_Proteus_Display();
        osDelay(6000); 
        
        rand_seed = rand_seed * 1103515245 + 12345;
        uint16_t src_floor = (rand_seed / 65536) % NUM_FLOORS;
        rand_seed = rand_seed * 1103515245 + 12345;
        uint16_t dest_floor = (rand_seed / 65536) % NUM_FLOORS;
        
        if (src_floor != dest_floor) {
            uint16_t request = (dest_floor << 8) | src_floor;
            UART_SendStr("[Simulator] Live Request: From Floor ");
            UART_SendNum(src_floor);
            UART_SendStr(" to ");
            UART_SendNum(dest_floor);
            UART_SendStr("\r\n");
            osMessageQueuePut(requestQueueHandle, &request, 0, 0); 
        }
    }
    
    osDelay(50); 
  }
  /* USER CODE END 5 */
}

void StartTask02(void *argument) {
  (void)argument; uint16_t request;
  for(;;){
      if (osMessageQueueGet(requestQueueHandle, &request, NULL, osWaitForever) == osOK) {
        uint8_t src = request & 0xFF; uint8_t dest = (request >> 8) & 0xFF;
        int best_elevator = -1; int min_cost = 100; 
        osMutexAcquire(elevatorMutexHandle, osWaitForever); 
        for (int i = 0; i < NUM_ELEVATORS; i++) {
            int cost = abs((int)elevators[i].current_floor - (int)src);
            if (elevators[i].state == STATE_IDLE) { cost += 0; } 
            else if ((elevators[i].state == STATE_MOVING_UP && src >= elevators[i].current_floor) || (elevators[i].state == STATE_MOVING_DOWN && src <= elevators[i].current_floor)) { cost += 2; } 
            else { cost += 8; }
            if (cost < min_cost) { min_cost = cost; best_elevator = i; }
        }
        if (best_elevator != -1) { elevators[best_elevator].target_mask |= (1UL << src); elevators[best_elevator].target_mask |= (1UL << dest); Log_Controller(src, dest, best_elevator, min_cost); }
        osMutexRelease(elevatorMutexHandle); 
    }
  }
}

void StartTask03(void *argument) {
  uint8_t my_id = 0; if (argument != NULL) { my_id = *(uint8_t*)argument; }
  for(;;){
    osMutexAcquire(elevatorMutexHandle, osWaitForever);
    Elevator_t *self = &elevators[my_id];
    switch (self->state) {
        case STATE_IDLE:
            if (self->target_mask != 0) {
                int target_floor = -1;
                for (int f = 0; f < NUM_FLOORS; f++) { if (self->target_mask & (1UL << f)) { target_floor = f; break; } }
                if (target_floor != -1) { if (target_floor == self->current_floor) { self->state = STATE_DOOR_OPEN; } else if (target_floor > self->current_floor) { self->state = STATE_MOVING_UP; } else { self->state = STATE_MOVING_DOWN; } }
            } break;
        case STATE_MOVING_UP:
            self->current_floor++; Update_Proteus_Display(); Log_Elevator(my_id, "Moving UP.", self->current_floor);
            osMutexRelease(elevatorMutexHandle); osDelay(1500); osMutexAcquire(elevatorMutexHandle, osWaitForever);
            if (self->target_mask & (1UL << self->current_floor)) { self->state = STATE_DOOR_OPEN; } break;
        case STATE_MOVING_DOWN:
            self->current_floor--; Update_Proteus_Display(); Log_Elevator(my_id, "Moving DOWN.", self->current_floor);
            osMutexRelease(elevatorMutexHandle); osDelay(1500); osMutexAcquire(elevatorMutexHandle, osWaitForever);
            if (self->target_mask & (1UL << self->current_floor)) { self->state = STATE_DOOR_OPEN; } break;
        case STATE_DOOR_OPEN:
            Log_Elevator(my_id, "Opening Doors...", self->current_floor); self->target_mask &= ~(1UL << self->current_floor); self->state = STATE_DOOR_CLOSE;
            osMutexRelease(elevatorMutexHandle); osDelay(1500); osMutexAcquire(elevatorMutexHandle, osWaitForever); break;
        case STATE_DOOR_CLOSE:
            Log_Elevator(my_id, "Closing Doors.", -1); self->state = STATE_IDLE;
            osMutexRelease(elevatorMutexHandle); osDelay(1000); osMutexAcquire(elevatorMutexHandle, osWaitForever); break;
    }
    osMutexRelease(elevatorMutexHandle); osDelay(100); 
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0}; RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI; RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT; RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) { Error_Handler(); }
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI; RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1; RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK) { Error_Handler(); }
}

static void MX_USART1_UART_Init(void)
{
  huart1.Instance = USART1; huart1.Init.BaudRate = 115200; huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1; huart1.Init.Parity = UART_PARITY_NONE; huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE; huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK) { Error_Handler(); }
}

static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5, GPIO_PIN_RESET);
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP; GPIO_InitStruct.Pull = GPIO_NOPULL; GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) { if (htim->Instance == TIM4) { HAL_IncTick(); } }
void Error_Handler(void) { __disable_irq(); while (1) {} }