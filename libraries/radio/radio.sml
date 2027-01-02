(* Radio: texts and numbers from board to board, over Bluetooth, with no pairing.  The
   project file's line of it is radio = "RADIO", or radio = { at = "RADIO", group = 7 }
   where several groups of boards are in one room.  Every board of the group that listens
   hears what one sends, and nobody answers that it did.  Anybody in range can hear a
   message and send one, in every group, so nothing said here is a secret or proves who
   said it. *)
structure Radio :> sig
  (* The board's radio, as main takes it.  It listens from the program's start on. *)
  type radio = Packet.messages

  datatype message = Text of string | Number of int | Named of string * int

  (* Sends a text: as much of it as 124 bytes have room for, which is 124 letters without
     accents, and no half of a character.  A message is on its way for a fifth of a
     second, in which it is said six times.  Two can be on their way, and a call behind
     those waits for the first of them to be over. *)
  val send : radio * string -> unit

  (* Sends a number. *)
  val sendNumber : radio * int -> unit

  (* Sends a number with a name, of which 32 bytes go. *)
  val sendNamed : radio * string * int -> unit

  (* The oldest message that came and was not answered here yet, or NONE where there is
     none now or the oldest was no message of these three.  It never waits.  A message is
     heard once, however often it was said.  Eight wait here, and what comes while they do
     may be lost. *)
  val heard : radio -> message option
end = struct
  type radio = Packet.messages

  datatype message = Text of string | Number of int | Named of string * int

  (* The first bytes of a text, as many as there is room for, up to the end of a whole
     character. *)
  fun start (text, room) =
    let
      val bytes = String.toBytes text
      fun isInside i = U8.andb (Bytes.sub (bytes, i), 0wxC0) = 0wx80
      fun ending i = if isInside i then ending (i - 1) else i
    in
      if Bytes.length bytes <= room then bytes else Bytes.slice (bytes, 0, ending room)
    end

  (* Each message is its form, a byte, and what the form has. *)
  fun put (radio, write) =
    case Packet.send (radio, write) of
      Ok () => ()
    | Err Packet.Send.Busy => (Process.sleep (Time.fromMilliseconds 10); put (radio, write))
    | Err (Packet.Send.Callback _) => General.unreachable ()

  fun send (radio, text) =
    let val text = start (text, 124)
    in put (radio, fn room => Buffer.buildInto (room, <<1:u8, text:bytes>>)) end

  fun sendNumber (radio, number) =
    put (radio, fn room => Buffer.buildInto (room, <<2:u8, number:i32le>>))

  fun sendNamed (radio, name, number) =
    let val name = start (name, 32)
    in put (radio, fn room => Buffer.buildInto (room, <<3:u8, number:i32le, name:bytes>>)) end

  (* A text of somebody else's, in the heap, or nothing where it is none. *)
  fun text bytes = String.fromBytes (Bytes.copyHeap bytes)

  fun read message =
    case message of
      <<1:u8, words:bytes>> => Option.map Text (text words)
    | <<2:u8, number:i32le>> => SOME (Number number)
    | <<3:u8, number:i32le, name:bytes>> =>
        Option.map (fn name => Named (name, number)) (text name)
    | _ => NONE

  fun heard radio =
    case Packet.take (radio, read) of
      Ok message => message
    | Err Packet.Take.Empty => NONE
end
