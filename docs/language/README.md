# Everything about SML/M, page by page

[The guide](../guide/README.md) is the place to begin. These pages come after it: some show one thing at work, and some
have every function, for looking things up. Whoever knows Standard ML can begin at
[Coming from Standard ML](standard-ml.md). [What was tried](../tried.md) says which examples, libraries and parts a
real board has run.

## Learn the language, coming from Python

| You want to | Page |
|---|---|
| see in ten minutes what is different | [SML/M for programmers](for-programmers.md) |
| let a light blink, with its pin in a file of its own | [1. A program and its board](1-a-program-and-its-board.md) |
| write a loop where nothing changes | [2. A name keeps its value](2-a-name-keeps-its-value.md) |
| calculate, and read what the compiler says of types | [3. Functions, and types that you do not write](3-functions-and-types.md) |
| say what a thing can be, and forget no case | [4. Cases in the place of classes](4-cases.md) |

## Write a program

| You want to | Page |
|---|---|
| Know what a program is made of | [The language, piece by piece](the-language.md) |
| Say a line on the computer's screen | [Saying a line of text](log.md) |
| Calculate, or make one kind of number of another | [Numbers](numbers.md) |
| Put a text together, or take one apart | [Text](text.md) |
| Keep many values, or say that there is none | [Many values, or none](many-values.md) |
| Throw a die | [Numbers by chance](chance.md) |
| Do several things at once, or something every second | [Waiting for messages](waiting.md) |
| Say which pins and parts the program uses | [The project file](project-file.md) |
| Use a ready-made part for one sensor or motor, for two, and for work beside the rest | [Programs with libraries](programs-with-libraries.md) |

## Light, sound and movement

| You want to | Page |
|---|---|
| Light a strip or a panel of color LEDs | [Lighting a strip of color LEDs](color-leds.md) |
| Put its colors right, when red comes out green | [When a light shows the wrong colors](color-lights.md) |
| Play a tune | [Playing a tune](tones.md) |
| Play sounds on a T-Deck's or a micro:bit's own speaker | [Sounds from a board's own speaker](sounds.md) |
| Hear a clap, or how loud it is | [How loud it is](microphone.md) |
| Feel a finger on a micro:bit's logo or rings | [A touch on the micro:bit](touch.md) |
| Record what you say, and play it | [Record what you say](recording.md) |
| Send texts and numbers from board to board | [Messages from board to board](radio.md) |
| Send what you say from board to board | [Your voice on the other board](voice.md) |
| Turn a servo or a stepper motor, or drive a motor or a robot | [Servos, motors and a robot](motors.md) |
| Show text and pictures | [Text and pictures on a small screen](screens.md) |
| Show letters on a display of two lines, as many kits have | [Letters on a character display](lcd.md) |
| Choose a game, or make one | [A small game on a small screen](games.md) |

## Know what goes on around the board

| You want to | Page |
|---|---|
| Know when a button is pressed | [Reading a button](buttons.md) |
| Know how far a thumb joystick is pushed | [A thumb joystick](analog.md#a-thumb-joystick) |
| Read a knob, or another part that gives a voltage | [Reading a voltage](analog.md) |
| Measure temperature, humidity or the pressure of the air | [Measuring temperature and humidity](climate.md) |
| Measure how far away something is | [Measuring a distance](distance.md) |
| Measure light | [Measuring light](light.md) |
| Know how bright it is by a micro:bit's own LEDs | [How bright it is](light-level.md) |
| Notice that somebody comes, notice rain, or switch something with a relay | [A motion detector, a relay and a rain plate](relay-and-detectors.md) |
| Know the date and the time | [The date and the time](clock.md) |
| Know where north is | [Where north is](compass.md) |
| Read what somebody types on a T-Deck | [Reading a keyboard](keyboard.md) |
| Let a phone read or set a value, by Bluetooth | [Bluetooth](every-device.md#every-function-of-bluetooth) |
| Know how warm the chip is | [Reading the chip's temperature](temperature.md) |

## Join a part that has no page here

| You want to | Page |
|---|---|
| Join a part with two wires, `SDA` and `SCL` | [Sensors on two wires: I2C](i2c.md) |
| Join a part with a clock, two lines for data and a select line | [Parts on an SPI bus](spi.md) |
| Hear a GPS module, or another board | [A serial line](serial.md) |
| Read the bytes that a part sends | [Bytes](bytes.md) |
| Write a library for it | [Writing a library](writing-a-library.md) |
| Be told by a device, in the place of asking it again and again | [When a device has something to say](watching.md) |
| Know what a pin does once your program has ended, before you join a motor or a relay | [What a pin does when your app ends](when-your-app-ends.md) |

## Look something up

| You look for | Page |
|---|---|
| What each kind of device can do, and every answer it may give | [Every device](every-device.md) |
| A library, a ready-made part of a program | [Libraries](libraries.md) |
| Every function for processes, messages, waiting and time | [Processes and time](processes.md) |
| What `smlm` can do, and what its messages mean | [`smlm`, command by command](../smlm.md) |
| A function by its name | The page of its group, below |

| Group | Page |
|---|---|
| `Int`, `I8` to `I64`, `U8` to `U64`, `Real`, `F32`, `Math`, `Random` | [Numbers](numbers.md) |
| `String`, `Char`, `StringCvt` | [Text](text.md) |
| `List`, `ListPair`, `Vector`, `Array`, `Option`, `Result`, `Bool`, `General` | [Many values, or none](many-values.md) |
| `Bytes`, `Bits`, `Buffer`, `Parse` | [Bytes](bytes.md) |
| `Process`, `Reply`, `Service`, `Time`, `Log` | [Processes and time](processes.md) |
| `Pin`, `Pwm`, `Analog`, `Pulse`, `I2c`, `Spi`, `Stream`, `ColorLed`, `Color`, `Light`, `Temperature`, `Bluetooth` | [Every device](every-device.md) |
| `Button`, `Screen`, `Servo` and the others of a library | [Libraries](libraries.md) |
