
from machine import Pin, time_pulse_us
from time import sleep, sleep_us, ticks_ms, ticks_diff

# Capacitive touch sensor
touch = Pin(14, Pin.IN)

# Ultrasonic sensor
trig = Pin(2, Pin.OUT)
echo = Pin(3, Pin.IN)

# Raspberry Pi Pico onboard LED
led = Pin(25, Pin.OUT)

trig.value(0)
led.value(0)

# System variables
measuring = False
touch_handled = False

last_measurement = 0
last_blink = 0

blink_state = 0
distance = 0

print("Distance Measurement System")
print("Tap sensor to START / STOP")

while True:

    current_time = ticks_ms()

    # TOUCH SENSOR - ON/OFF TOGGLE
    if touch.value() == 1 and not touch_handled:

        sleep(0.05)

        if touch.value() == 1:

            measuring = not measuring
            touch_handled = True

            if measuring:
                print("\nMeasurement STARTED")
                last_measurement = 0

            else:
                print("\nMeasurement STOPPED")
                led.value(0)

    if touch.value() == 0:
        touch_handled = False

    # DISTANCE MEASUREMENT
    if measuring:

        if ticks_diff(current_time, last_measurement) >= 500:

            last_measurement = current_time

            trig.value(0)
            sleep_us(2)

            trig.value(1)
            sleep_us(10)
            trig.value(0)

            duration = time_pulse_us(echo, 1, 30000)

            if duration > 0:

                distance = duration * 0.0343 / 2

                print("Distance:",
                      round(distance, 2), "cm")

                # LED CONTROL BASED ON DISTANCE

                if distance < 10:
                    blink_state = 0
                    last_blink = current_time

                elif distance <= 30:
                    led.value(1)

                else:
                    led.value(0)

            else:
                print("No echo received")
                distance = 999
                led.value(0)

        # RAPID LED BLINK BELOW 10 CM
        if 0 < distance < 10:

            if ticks_diff(current_time, last_blink) >= 100:

                last_blink = current_time
                blink_state = not blink_state

                led.value(blink_state)

    else:
        led.value(0)

    sleep(0.01)
