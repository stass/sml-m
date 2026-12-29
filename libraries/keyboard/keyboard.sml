(* Keyboard: the keyboard of the LilyGO T-Deck, a part on the I2C bus inside the board.

   Its functions wait by sleeping, so a message to the process that calls stays in its
   mailbox meanwhile.  start and read wait for the end of an exchange, which the bus
   bounds, and before it for a bus that still has another one, for as long as it has.
   key also waits for a person. *)
structure Keyboard :> sig
  (* The keyboard on its bus, as main takes it. *)
  type tdeck = I2c.device

  (* A keyboard that was started. *)
  type started

  (* NoAnswer: the keyboard did not acknowledge.
     Bus: the bus failed, or did not end the exchange in its time.  A key can be lost
     with it.
     Unexpected: the keyboard's reply was no whole one.
     After each of the three the keyboard is started again. *)
  datatype error = datatype Registers.error

  (* Has the keyboard answer characters, whatever an earlier program asked of it.  One
     that has just got its supply is silent for half a second or more, so it is asked
     again for two seconds before the last failure is the answer. *)
  val start : tdeck -> (started, error) result

  (* The key that was typed since the last read, or NONE.  The keyboard keeps one: a key
     that is typed before the last one was read takes its place.  Enter is #"\r", the
     key that deletes is #"\b", and every key is a character of ASCII.  A press for
     which the keyboard has no character is NONE.  Once it returns Ok, the keyboard has
     forgotten the key. *)
  val read : started -> (char option, error) result

  (* The next key, for a program with nothing else to do: it starts the keyboard and waits
     until somebody types, without end.  A key that was typed since the last call is the
     next one.  A press for which the keyboard has no character is passed over.  A keyboard
     that fails is started again a second later, as often as it needs, and the call says the
     first failure with Log.line. *)
  val key : tdeck -> char

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type tdeck = I2c.device
  datatype error = datatype Registers.error
  datatype started = Started of I2c.device

  (* The command for characters, and the only byte that is ever sent.  A write whose first
     byte is 0x20 to 0x23 would have the keyboard take a new firmware of its own, or stop
     its scan. *)
  val characters = 0wx04 : u8

  fun command part =
    Registers.exchange (part, 0, fn room => Buffer.buildInto (room, <<characters:u8>>), fn _ => SOME ())

  (* A keyboard that starts can also hold the bus, so any failure is asked again. *)
  fun askUntil (part, last) =
    case command part of
      Ok () => Ok (Started part)
    | Err error =>
        if Time.reached last then Err error
        else (Process.sleep (Time.fromMilliseconds 20); askUntil (part, last))

  fun start part = askUntil (part, Time.deadline (Time.fromSeconds 2))

  (* The keyboard answers a zero for no key.  For a capital it takes 32 from a letter, and
     does so too where a key has none, which gives a byte that is no character. *)
  fun read (Started part) =
    Registers.exchange (part, 1, fn _ => Ok (), fn reply =>
      case reply of
        <<0:u8>> => SOME NONE
      | <<key:u8>> =>
          if key < 0wx80 then SOME (SOME (Char.chr (U8.toInt key))) else SOME NONE
      | _ => NONE)

  fun explain NoAnswer = "the keyboard does not answer: switch the board off and on"
    | explain Bus = "the wires to the keyboard fail: switch the board off and on"
    | explain Unexpected = "the keyboard gives no whole answer: switch the board off and on"

  (* The keyboard keeps one key, so it is asked often. *)
  fun next started =
    let val* typed = read started
    in
      case typed of
        SOME key => Ok key
      | NONE => (Process.sleep (Time.fromMilliseconds 20); next started)
    end

  fun key keys =
    Registers.wait
      (keys, fn keys => let val* started = start keys in next started end, explain)
end
