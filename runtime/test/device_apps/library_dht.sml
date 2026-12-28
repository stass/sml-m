(* What the library of the two sensors reads in a reply, with no device: replies made of
   the times that the makers' sheets state, and of times at and behind both edges of what
   the library takes.  A wrong answer ends the process. *)
fun holds true = ()
  | holds false = General.unreachable ()

val pulse = 2000

(* The least, the usual and the greatest that any sheet of either sensor states, in
   microseconds: the wait behind the pulse, the answer's low and high, the low in front of
   each bit, and the high of a 0 and of a 1. *)
type stretch = {least : int, usual : int, most : int}
val wait : stretch = {least = 10, usual = 30, most = 200}
val low : stretch = {least = 75, usual = 80, most = 88}
val high : stretch = {least = 75, usual = 80, most = 92}
val gap : stretch = {least = 48, usual = 50, most = 58}
val zero : stretch = {least = 22, usual = 26, most = 30}
val one : stretch = {least = 68, usual = 70, most = 75}

(* A time of a reply may be wrong by so much, and an edge of the wire may be slow. *)
val recorder = 4
val edge = 6

(* The times of a whole reply: 65.2 percent and 35.1 degrees, the sheet's own example. *)
val example = [0x02, 0x8C, 0x01, 0x5F, 0xEE]

type lengths = {pulse : int, wait : int, low : int, high : int, gap : int, zero : int, one : int}

fun timesOf (numbers, {pulse, wait, low, high, gap, zero, one} : lengths) =
  let
    fun bits (_, 0, rest) = rest
      | bits (byte, left, rest) =
          bits (byte div 2, left - 1, gap :: (if byte mod 2 = 1 then one else zero) :: rest)
  in
    pulse :: wait :: low :: high :: List.foldr (fn (byte, rest) => bits (byte, 8, rest)) [] numbers
  end

fun replyOf (numbers, lengths) =
  let
    fun bytes time = [U8.fromInt (time mod 256), U8.fromInt (time div 256)]
    val times = timesOf (numbers, lengths)
  in Bytes.fromList (List.foldr (fn (time, rest) => bytes time @ rest) [] times) end

fun ofTime time = Bytes.buildHeap <<(U16.fromInt time):u16le>>

fun reads reply = holds (case Dht.decode (pulse, reply) of Ok (652, 351) => true | _ => false)
fun refuses reply = holds (case Dht.decode (pulse, reply) of Err Dht.Unexpected => true | _ => false)
fun silent reply = holds (case Dht.decode (pulse, reply) of Err Dht.NoAnswer => true | _ => false)

fun all (choose, own) =
  {pulse = own, wait = choose wait, low = choose low, high = choose high, gap = choose gap,
   zero = choose zero, one = choose one}
val usual : lengths = all (fn {usual, ...} : stretch => usual, pulse)

(* The reply with another time in this place, the first of them 0. *)
fun changed (reply, place, time) =
  let val behind = 2 * place + 2
  in
    Bytes.concatHeap
      [ Bytes.slice (reply, 0, 2 * place), ofTime time
      , Bytes.slice (reply, behind, Bytes.length reply - behind) ]
  end

(* A stretch in this place of the example is taken as far beyond the sheets as the
   recorder and the edge together, and no further. *)
fun edges reply (place, {least, most, ...} : stretch) =
  let val beyond = recorder + edge
  in
    reads (changed (reply, place, least - beyond));
    reads (changed (reply, place, most + beyond));
    refuses (changed (reply, place, least - beyond - 1));
    refuses (changed (reply, place, most + beyond + 1))
  end

fun main ((), _) =
  let
    val whole = replyOf (example, usual)

    (* Every time at its least, less the recorder's figure, and at its greatest, with it. *)
    val () = reads whole
    val () = reads (replyOf (example, all (fn {least, ...} : stretch => least - recorder, pulse)))
    val () = reads (replyOf (example, all (fn {most, ...} : stretch => most + recorder,
                                           pulse + 2 * recorder)))

    (* The first bit of the example is a 0, and its seventh a 1. *)
    val () = List.app (edges whole)
      [ (0, {least = pulse, usual = pulse, most = pulse + recorder})
      , (2, low), (3, high), (4, gap), (82, gap), (5, zero), (17, one), (83, zero) ]

    (* A wait has no time that is too short to be one. *)
    val () = reads (changed (whole, 1, #most wait + recorder + edge))
    val () = refuses (changed (whole, 1, #most wait + recorder + edge + 1))

    (* The greatest 0, 30, is recorded as 34 at the most, and the least 1, 68, as 64 at the
       least.  What the library takes for them ends at 40 and begins at 58, so each keeps 6
       to the end of its window, and the 17 between are no bit. *)
    val () = List.app (fn time => refuses (changed (whole, 5, time))) [41, 49, 57]
    val () = List.app (fn time => refuses (changed (whole, 17, time))) [41, 49, 57]

    (* Each bit turned alone, one of the sum's too, so that the two do not fit. *)
    fun turned place =
      if place > 83 then ()
      else
        let val isOne = Bytes.sub (whole, 2 * place) = U8.fromInt (#one usual)
        in
          refuses (changed (whole, place, if isOne then #zero usual else #one usual));
          turned (place + 2)
        end
    val () = turned 5

    (* A reply of every length short of the whole: the pulse alone is no answer. *)
    fun short 84 = ()
      | short count =
          ( (if count = 1 then silent else refuses) (Bytes.slice (whole, 0, 2 * count))
          ; short (count + 1) )
    val () = short 0
    val () = refuses (Bytes.concatHeap [whole, ofTime (#usual gap)])
    val () = refuses (Bytes.slice (whole, 0, 7))
    val () = refuses (ofTime (pulse - 11))
    val () = refuses (ofTime (pulse + 15))
    val () = silent (ofTime (pulse + 14))

    (* Highs too short for any bit, though the sum of nothing but 0 is right. *)
    val () = holds (case Dht.decode (pulse, replyOf ([0, 0, 0, 0, 0], usual)) of
                      Ok (0, 0) => true
                    | _ => false)
  in
    refuses (replyOf ([0, 0, 0, 0, 0], {pulse = pulse, wait = 30, low = 80, high = 80, gap = 50,
                                        zero = 10, one = 70}))
  end
