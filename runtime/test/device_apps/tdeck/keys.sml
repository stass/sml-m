(* Says each key that is typed on the T-Deck's keyboard: a character as itself, and any
   other, as Enter's, by its number. *)

(* The keyboard answers characters from this command on. *)
val characters = 0wx04 : u8

(* An exchange at its end: what the part answered, or why it did not. *)
datatype outcome = Answered of int | Silent | Lost of string

fun outcome (keys : I2c.device) =
  case I2c.answer (keys, fn reply =>
      case reply of
        <<key:u8, _:bytes>> => U8.toInt key
      | _ => 0) of
    Ok key => Answered key
  | Err I2c.Answer.Empty =>
      ( Process.sleep (Time.fromMilliseconds 1)
      ; outcome keys )
  | Err I2c.Answer.NoAnswer => Silent
  | Err I2c.Answer.Timeout => Lost "the keyboard held the bus"
  | Err I2c.Answer.Unavailable => Lost "the bus failed"

fun ask (keys : I2c.device) =
  case I2c.exchange (keys, 1, fn _ => Ok ()) of
    Ok () => outcome keys
  | Err _ => Lost "the bus is busy"

fun switch (keys : I2c.device) =
  case I2c.exchange (keys, 0, fn room => Buffer.buildInto (room, <<characters:u8>>)) of
    Ok () => outcome keys
  | Err _ => Lost "the bus is busy"

fun name key =
  if key > 32 andalso key < 127 then "key " ^ String.str (Char.chr key)
  else "key number " ^ Int.toString key

(* Asks fifty times a second, and says a failure of the bus once until it is over. *)
fun listen (keys, well) =
  let
    val now =
      case ask keys of
        Answered 0 => true
      | Answered key => (Log.line (name key); true)
      | Silent => (if well then Log.line "the keyboard stopped answering" else (); false)
      | Lost why => (if well then Log.line why else (); false)
  in
    ( Process.sleep (Time.fromMilliseconds 20)
    ; listen (keys, now) )
  end

(* The keyboard may need half a second or more after it gets its supply, and until then it
   can be silent or hold the bus, so it is asked again. *)
fun start (keys, tries) =
  let
    fun again why =
      if tries = 0 then Log.line why
      else
        ( Process.sleep (Time.fromMilliseconds 20)
        ; start (keys, tries - 1) )
  in
    case switch keys of
      Answered _ =>
        ( Log.line "the keyboard answers: type"
        ; listen (keys, true) )
    | Silent => again "no keyboard answers"
    | Lost why => again why
  end

fun main ({keys : I2c.device}, _) = start (keys, 100)
