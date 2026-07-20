# 🏢 Real-Time Multi-Elevator Smart Control System (STM32 + FreeRTOS)

[![STM32](https://img.shields.io/badge/Microcontroller-STM32F103C8T6-blue.svg?style=for-the-badge&logo=stmicroelectronics)](https://www.st.com/)
[![FreeRTOS](https://img.shields.io/badge/RTOS-FreeRTOS%20v10-green.svg?style=for-the-badge&logo=freertos)](https://www.freertos.org/)
[![Keil uVision](https://img.shields.io/badge/IDE-Keil%20uVision%20v5%20(AC6)-red.svg?style=for-the-badge)](https://www.keil.com/)
[![Proteus](https://img.shields.io/badge/Simulation-Proteus%208.13-orange.svg?style=for-the-badge)](https://www.labcenter.com/)
[![Language](https://img.shields.io/badge/Language-C99-00599C.svg?style=for-the-badge&logo=c)](https://en.cppreference.com/w/c)
[![License](https://img.shields.io/badge/License-MIT-brightgreen.svg?style=for-the-badge)](LICENSE)

An industrial-grade, deterministic, real-time control system designed for dispatching and synchronizing **3 independent elevator cabins across a 20-floor high-rise building (Floors 00–19)**. Built on the **ARM Cortex-M3 (STM32F103C8T6)** microcontroller utilizing **FreeRTOS** kernel primitives, lightweight hardware LCD drivers, and an adaptive Cost-Function scheduling algorithm.

---

## 📌 Executive Summary

Traditional elevator controllers rely on linear, polling-based architectures (**Super-Loop**) that suffer from non-deterministic delay (jitter), CPU blocking during door/motor delays, and inefficient cabin routing under high traffic. 

This project solves those limitations by leveraging **FreeRTOS preemptive multitasking**, thread synchronization via **Mutexes** and **Message Queues**, and a custom **Cost-Function Optimization Solver**. The system ensures zero-blocking execution, ultra-low interrupt latency, dynamic floor allocation, and full visual telemetry on a 16x2 character LCD alongside a Virtual UART terminal.

---

## 🛠️ Software Stack & Hardware Specification

| Category | Component / Tool | Specifications & Usage |
| :--- | :--- | :--- |
| **Microcontroller** | STM32F103C8T6 | ARM Cortex-M3 core @ 8MHz / 72MHz, 64KB Flash, 20KB SRAM |
| **RTOS Kernel** | FreeRTOS v10 (CMSIS-RTOS2) | Preemptive scheduler, Mutexes, Message Queues, Dynamic Thread Allocator |
| **Toolchain & Compiler** | Keil uVision 5 (Arm Compiler 6 - AC6) | C99 standard compilation, linker optimization, memory layout inspection |
| **Peripheral Configurator**| STM32CubeMX | Initial HAL code generation, clock tree configuration, GPIO pinout mapping |
| **Simulation Platform** | Proteus Professional 8.13 | Complete hardware simulation (MCU, 16x2 LCD, PA0 Button, USART1 UART) |
| **Version Control** | Git & GitHub | Modular codebase management, versioning, and technical documentation |

---

## 🧮 Optimization Algorithm: Cost Function Model

To minimize passenger wait time and motor wear, the central dispatch task (`TaskControl`) evaluates an adaptive cost function for every incoming floor request across all 3 elevator cabins ($i \in \{0, 1, 2\}$):

$$\text{Cost}_i = \vert{}\text{Floor}_{\text{current}, i} - \text{Floor}_{\text{source}}\vert{} + \text{Penalty}_{\text{state}, i}$$

$$\text{Target Cabin} = \arg\min_{i} (\text{Cost}_i)$$

### Parameter Breakdown:
1. **Physical Distance ($\vert{}\text{Floor}_{\text{current}, i} - \text{Floor}_{\text{source}}\vert{}$):** Absolute floor count between cabin $i$ and requested pickup floor.
2. **State Penalty ($\text{Penalty}_{\text{state}, i}$):**
   * **Idle Cabin (`STATE_IDLE`):** $\text{Penalty} = 0$ *(Immediate response availability)*
   * **Moving in Request Direction:** $\text{Penalty} = 2$ *(Pickup along the way)*
   * **Moving in Opposite Direction:** $\text{Penalty} = 8$ *(High penalty due to deceleration, door cycle, and direction reversal)*

---

## 🏗️ System Architecture & Thread Hierarchy

```text
                           +-----------------------------------+
                           |  Push-Button Input (PA0) / UART   |
                           +-----------------------------------+
                                             |
                                             v
                           +-----------------------------------+
                           |           DefaultTask             |
                           |  (True Random Call Generator)     |
                           +-----------------------------------+
                                             |
                                             v  [Message Queue: requestQueue]
                           +-----------------------------------+
                           |           TaskControl             |
                           |    (Cost Function Solver Task)    |
                           +-----------------------------------+
                                             |
                 +---------------------------+---------------------------+
                 |                           |                           |
                 v                           v                           v
         +---------------+           +---------------+           +---------------+
         | TaskElevator0 |           | TaskElevator1 |           | TaskElevator2 |
         |  (Elevator 0) |           |  (Elevator 1) |           |  (Elevator 2) |
         +---------------+           +---------------+           +---------------+
                 \                           |                           /
                  +--------------------------+--------------------------+
                                             |
                                             v  [Mutex: elevatorMutex]
                           +-----------------------------------+
                           |       LCD 16x2 Character Display  |
                           |   (Atomic 4-Bit Parallel Driver)  |
                           +-----------------------------------+



