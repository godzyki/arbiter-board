# Cuprio brief: RC control arbiter board

Prompt text for Cuprio (English). Source of truth: hardware/board-requirements.md and docs/pinout.md.

---

Design a small control board ("arbiter") for an RC differential-drive vehicle. It selects one of three RC sources and drives two ESCs with PWM. Keep the board simple, 2 layers if possible, hand-solderable parts: passives 0603 minimum (0805 for power-path and bulk parts), no 0402 or smaller. JLCPCB-assemblable. Do not auto-route blindly: place parts logically and route by hand-style rules (see Layout rules).

## MCU and clock
- STM32G474VET6, LQFP100. Use exactly the pin assignment below (firmware is already written for it).
- 8 MHz crystal on PF0 (OSC_IN) / PF1 (OSC_OUT), with load capacitors. Firmware runs PLL to 170 MHz.
- 3.3 V from an LDO fed from 5 V (at least 300 mA), 100 nF per VDD/VSS pair, separate filtered VDDA, bulk capacitor.
- BOOT0 (PB8) pulled to ground with a solder-jumper pad to 3.3 V. No BOOT button. No reset button required (NRST on the SWD pads).

## Power input
- External 5 V DC, up to 5 A, soldered to pads (no connector).
- Input protection: main fuse or PTC (hold about 3-5 A), TVS diode on the 5 V rail, reverse-polarity protection with a P-channel MOSFET (optional, keep it small and placeable as DNP).
- The 5 V rail also feeds two receivers (ELRS and HotRC) through SEPARATE resettable fuses, one per receiver (hold about 0.5-1 A each, 0603/1206 PTC), placed in the +5 V line of each receiver connector. A short in one receiver must trip only its own fuse and must never take down the MCU supply. Receiver fuses must trip well before the main fuse.
- Receivers draw about 0.1-0.3 A each. Add generous bulk capacitance (at least 100 uF on 5 V input, 10-22 uF on 3.3 V) and a 10 uF plus 100 nF near each receiver connector.

## Inputs (UART receive only, 3.3 V logic)
| Signal | Pin | Peripheral | Note |
|---|---|---|---|
| main (Raspberry Pi) CRSF RX | PA10 | USART1_RX | 420000 baud |
| sub1 (ELRS receiver) CRSF RX | PA3 | USART2_RX | 420000 baud |
| sub2 (HotRC receiver) SBUS RX | PB11 | USART3_RX | 100000 baud, inverted signal handled inside the MCU (RXINV), no external inverter |

- Each input: 220 ohm series resistor, pull-up on the two CRSF inputs and pull-down on the SBUS input (defined idle level when cable is disconnected), low-capacitance ESD diode to ground (must not slow 420 kbaud).
- No transmit lines are used. Keep PA9, PA2, PB10 free as test pads.

## Outputs: two PWM channels to ESCs
- Left ESC signal: PA6 (TIM3_CH1). Right ESC signal: PA7 (TIM3_CH2). 3.3 V, 50 Hz, 1000-2000 us.
- Each line: 100-330 ohm series resistor and a 10-47 kOm pull-down to ground, so the line stays low when the MCU pin is high-impedance (after reset or fault). This is a safety requirement.
- Solder pads per ESC: signal and GND only. Do NOT connect the ESC 5 V (BEC) line to the board.

## Indicators
- LEDs with resistors: MAIN on PE2, SUB1 on PE3, SUB2 on PE4, red STOP on PE5, debug on PE6. Active high (pin high = LED on).

## Programming
- 4-pin SWD pad row plus NRST: 3V3, SWDIO (PA13), SWCLK (PA14), NRST, GND. No on-board programmer.

## Reserved (pads only, nothing populated)
- FDCAN1: PD0 (RX), PD1 (TX) broken out to pads.
- Wheel speed inputs: PB6, PB7 (TIM4_CH1/CH2) to pads with 3.3 V protection.

## Connections (all just solder pads, in groups)
- Power 5 V in: +5 V, GND
- Raspberry Pi: RX line, GND
- ELRS receiver: +5 V, GND, signal
- HotRC receiver: +5 V, GND, signal
- ESC left: signal, GND. ESC right: signal, GND.
- All grounds common.

## Layout rules (the previous version was routed badly)
- Group by function: power input, MCU in the centre, UART inputs on one edge, PWM and ESC pads on the opposite edge, receiver pads near their UART inputs.
- Solid ground plane on one layer, no splits under signal traces. Short, direct 5 V and 3.3 V paths.
- Decoupling capacitor right next to every VDD pin with a short return to the ground plane. VDDA filtered, close to the pin.
- Crystal and its load capacitors right next to PF0/PF1, short symmetric traces, ground guard, no other traces under it.
- UART RX traces short and away from the PWM outputs. Series resistors and ESD diodes next to the connector pads, not near the MCU.
- Use 45-degree or arc corners, no acute angles, trace width for 5 A on the power path (check the copper current simulation), vias stitching the ground.
- Silkscreen labels for every pad group and polarity.

## Checks requested
- Verify every pin function against the STM32G474VET6 datasheet and tell me about any conflict.
- Confirm the PWM pull-downs and the PA6/PA7 assignment survive routing.
- Give me the final pin table (pin, function, net) so I can compare it with firmware/app/board.h.
- Export an editable KiCad project, Gerber, BOM and pick-and-place.
