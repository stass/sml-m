(* The library of the T-Deck's keyboard over the part that the app runners play, whose
   register 0 is what a reply begins with where nothing was sent: no key, keys and every
   byte that is none, a part that fails in each way, one that answers late or never, and
   an exchange that nobody took.  A wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun put (part, register, value) =
  holds (case Registers.write (part, register, value) of Ok () => true | Err _ => false)

(* What the keyboard answers from now on. *)
fun typed (part, key) = put (part, 0wx00, key)

(* What becomes of the exchanges from now on, a byte for each and the last for all behind
   it: 0 whole, 1 not acknowledged, 2 no end in time, 3 a failure of the bus, 4 late, and 5
   no end in time, behind which the bus is of no use. *)
fun fated (part, fates : bytes) =
  let
    fun over () =
      case I2c.answer (part, fn _ => ()) of
        Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); over ())
      | Ok () => ()
      | Err _ => General.unreachable ()
  in
    ( holds (case I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, fates:bytes>>)) of
               Ok () => true
             | Err _ => false)
    ; over () )
  end

fun reads (keyboard, wanted) =
  holds (case (Keyboard.read keyboard, wanted) of
           (Ok (SOME key), SOME other) => key = other
         | (Ok NONE, NONE) => true
         | _ => false)

fun fails (outcome, wanted : Keyboard.error) =
  holds (case outcome of Ok _ => false | Err error => error = wanted)

fun started part =
  case Keyboard.start part of Ok keyboard => keyboard | Err _ => General.unreachable ()

(* A keyboard that never answers is asked for two seconds, and not for three. *)
fun givesUp (part, wanted) =
  let
    val two = Time.deadline (Time.fromSeconds 2)
    val three = Time.deadline (Time.fromSeconds 3)
  in
    ( fails (Keyboard.start part, wanted)
    ; holds (Time.reached two)
    ; holds (not (Time.reached three)) )
  end

fun main ({part : I2c.device}, _) =
  let
    val keyboard = started part
    val () = reads (keyboard, NONE)
    val () = List.app (fn (byte, key) => (typed (part, byte); reads (keyboard, SOME key)))
      [ (0wx68, #"h"), (0wx49, #"I"), (0wx0D, #"\r"), (0wx08, #"\b"), (0wx20, #" ")
      , (0wx01, Char.chr 1), (0wx7F, Char.chr 127) ]

    (* A text takes no character above 127. *)
    val () = List.app (fn byte => (typed (part, byte); reads (keyboard, NONE)))
      [0wx80, 0wxE0, 0wxFF]
    val () = typed (part, 0wx00)
    val () = reads (keyboard, NONE)

    val () = typed (part, 0wx61)
    val () = fated (part, Bytes.buildHeap <<1:u8, 2:u8, 3:u8, 4:u8, 0:u8>>)
    val () = fails (Keyboard.read keyboard, Keyboard.NoAnswer)
    val () = fails (Keyboard.read keyboard, Keyboard.Bus)
    val () = fails (Keyboard.read keyboard, Keyboard.Bus)
    val () = reads (keyboard, SOME #"a")

    (* The outcome of an exchange of the program's own is dropped. *)
    val () = holds (case I2c.exchange (part, 1, fn _ => Ok ()) of Ok () => true | Err _ => false)
    val () = reads (keyboard, SOME #"a")

    (* One that starts is silent, or holds the bus, and then answers. *)
    val () = fated (part, Bytes.buildHeap <<1:u8, 1:u8, 2:u8, 3:u8, 1:u8, 0:u8>>)
    val () = reads (started part, SOME #"a")

    val () = fated (part, Bytes.buildHeap <<1:u8>>)
    val () = givesUp (part, Keyboard.NoAnswer)
    val () = fated (part, Bytes.buildHeap <<3:u8>>)
    val () = givesUp (part, Keyboard.Bus)
    val () = fated (part, Bytes.buildHeap <<0:u8>>)
    val keyboard = started part
    val () = reads (keyboard, SOME #"a")

    val () = fated (part, Bytes.buildHeap <<5:u8>>)
    val () = fails (Keyboard.read keyboard, Keyboard.Bus)
  in
    fails (Keyboard.read keyboard, Keyboard.Bus)
  end
