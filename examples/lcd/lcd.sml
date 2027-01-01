(* How warm the board's chip is, on a display of two lines. *)
fun run (lcd, chip) =
  ( Lcd.print (lcd, "The chip has\n" ^ Int.toString (Temperature.read chip div 1000) ^ " \u00B0C")
  ; Process.sleep (Time.fromSeconds 1)
  ; run (lcd, chip) )

fun main {lcd : Lcd.display, chip : Temperature.sensor} = run (lcd, chip)
