# Sonar
UCR CS120B Final Project. 

I’d like to present my final project from my Embedded Systems class: The Ultrasonic Sonar and Radar System

Using a Stepper Motor/Motor Driver, a Distance Sensor, an ST7735, a joystick, and an Arduino Uno my project can sense when an object is within range, displaying the result on the ST7735 screen

The Sonar has 4 different options of control/range based off of two different inputs:
The top button is the mode input. The Sonar starts off as automatic, but when the top button is pressed and released the sweep is controlled by the joystick. To go back to automatic the top button will be pressed and released again. 
The bottom button is the range. The Sonar starts with 180 degree range, but when the button is pressed and released the sweep will stay within a custom 90 degree range, depending on the last angle, until pressed and released once more. 

Both buttons can be used concurrently, allowing for 4 different controls (auto 180, auto 90, manual 180, manual 90). 

Check out my YouTube Video to see the project in action! And thank you to UCR’s CS/EE 120B course for cultivating my passion for embedded systems!

https://youtu.be/4npEXJntSYAsi=kDbWXD09QkOiMdwT
