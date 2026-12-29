(* Tries to send the T-Deck's keyboard the 41 bytes that would open an update of its
   firmware, and to read as many, and then sets its light, to 1 where both were refused. *)

fun fill (room : local Buffer.writer, left) =
  if left = 0 then Ok ()
  else
    case Buffer.buildInto (room, <<0wx20:u8>>) of
      Ok () => fill (room, left - 1)
    | full => full

fun settle (keys : I2c.device) =
  case I2c.answer (keys, fn _ => ()) of
    Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); settle keys)
  | _ => ()

fun light (keys : I2c.device, level) =
  case I2c.exchange (keys, 0, fn room =>
      Buffer.buildInto (room, <<0wx01:u8, level:u8>>)) of
    Ok () => settle keys
  | Err _ => Log.line "the light was not set"

fun main ({keys : I2c.device}, _) =
  let
    val written =
      case I2c.exchange (keys, 0, fn room => fill (room, 41)) of
        Err (I2c.Exchange.Callback _) => (Log.line "41 bytes are too many to send"; true)
      | Err _ => false
      | Ok () => (settle keys; false)
    val read =
      case I2c.exchange (keys, 41, fn _ => Ok ()) of
        Err I2c.Exchange.TooLarge => (Log.line "41 bytes are too many to read"; true)
      | Err _ => false
      | Ok () => (settle keys; false)
  in
    light (keys, if written andalso read then 0w1 else 0w2)
  end
