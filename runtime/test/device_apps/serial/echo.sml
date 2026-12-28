(* Sends each line of text that arrives on a serial line back, in brackets, and
   where bytes are missing a question mark with their count in four bytes. *)

datatype msg = Input | Room

(* The bytes of the first line in input, its end included, or 0 without one. *)
fun lineLength (input : local bytes, from) =
  if from = Bytes.length input then 0
  else if Bytes.sub (input, from) = 0w10 then from + 1
  else lineLength (input, from + 1)

(* Writes the first line of input and answers its bytes, or 0 where there is none
   or too little room for it: then it stays, and is tried again. *)
fun answer (w, input : local bytes) =
  case lineLength (input, 0) of
    0 => 0
  | length =>
      let
        val text = Bytes.slice (input, 0, length - 1)
      in
        case Buffer.buildInto (w, <<0x5B:u8, text:bytes, 0x5D:u8, 10:u8>>) of
          Ok () => length
        | Err _ => 0
      end

(* The line goes from the one device's room into the other's, with no copy between. *)
fun attempt (rx, tx) =
  ignore (Stream.send (tx, fn w =>
    region r limit 32 in
      case Stream.take (rx, (fn input => answer (w, input)) at r) of
        Ok 0 => Err ()
      | Ok _ => Ok ()
      | Err (Stream.Take.Lost count) =>
          ( case Buffer.buildInto (w, <<0x3F:u8, count:u32be>>) of
              Ok () => Ok ()
            | Err _ => Err () )
      | Err _ => Err ()
    end))

fun run (self, rx, tx) : unit =
  ( ignore (Process.receive self)
  ; attempt (rx, tx)
  ; run (self, rx, tx) )

fun main ({rx : Stream.reader, tx : Stream.writer}, self) =
  ( ignore (Process.watch (rx, self, Input))
  ; ignore (Process.watch (tx, self, Room))
  ; run (self, rx, tx) )
