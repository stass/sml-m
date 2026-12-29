(* Blinks an LED twice a second, for as long as the board has power.
   The LED's pin is named in the file beside this one that ends in .toml. *)

(* On, wait, off, wait, and again: a loop is a function that calls itself.
   Change 250, thousandths of a second, to change the speed. *)
fun blink led =
  (Pin.set (led, true);
   Process.sleep (Time.fromMilliseconds 250);
   Pin.set (led, false);
   Process.sleep (Time.fromMilliseconds 250);
   blink led)

(* The program starts here, with the LED that the other file names. *)
fun main {led : Pin.output} = blink led
