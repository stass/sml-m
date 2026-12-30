fun main {oled : I2c.device} = Screen.print (Screen.create oled, "Hello!")
