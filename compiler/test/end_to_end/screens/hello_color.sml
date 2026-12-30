fun main {lcd : Spi.device, command : Pin.output, light : Pin.output} =
  ( Pin.set (light, true)
  ; Screen.print (Screen.createColor (Screen.tdeck, {bus = lcd, command = command}), "Hello!") )
