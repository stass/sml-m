(* Grid: a picture on 25 LEDs that have five rows and five columns of pins and no pin
   each, as the micro:bit V2's.  The one of a row and a column is lit while the row's
   pin is high and the column's low, so the process scan lights one row after another,
   up to 66 times a second in all, and an eye sees the five at once. *)
structure Grid :> sig
  type picture

  (* The picture of its five rows from the top, each five characters from the left: 1
     for a lit LED and 0 for a dark one.  Anything else ends the process, or the build
     where the picture is made at the top of a program. *)
  val picture : string list -> picture

  (* Sends a picture to the process that runs scan.  Once it returns Ok the picture
     waits in that process's mailbox.  The process takes the pictures in order, and each
     round of the rows shows the last that it has taken before the first row.  So this
     one is on the LEDs a round or two later, until the next one, or never where another
     overtakes it.  Err says why it was not taken: Full, for the moment, or Closed, once
     the process has ended. *)
  val show : picture Service.service * picture -> (unit, Process.sendError) result

  (* The entry of the process that lights the rows, each for three thousandths of a
     second.  It begins with a dark picture. *)
  val scan :
    { row1 : Pin.output, row2 : Pin.output, row3 : Pin.output, row4 : Pin.output,
      row5 : Pin.output, col1 : Pin.output, col2 : Pin.output, col3 : Pin.output,
      col4 : Pin.output, col5 : Pin.output }
    * picture Process.mailbox -> unit
end = struct
  val side = 5

  (* A bit for each LED, row after row; the lowest is the last one's. *)
  type picture = u32

  fun led (character, rest) =
    U32.orb (U32.shiftLeft (rest, 0w1),
      case character of #"0" => 0w0 | #"1" => 0w1 | _ => General.unreachable ())

  fun picture rows =
    if List.length rows = side andalso List.all (fn row => String.size row = side) rows
    then List.foldl led 0w0 (String.explode (String.concat rows))
    else General.unreachable ()

  fun lit (picture, y, x) =
    U32.andb (U32.shiftRight (picture, U32.fromInt (side * side - 1 - y * side - x)), 0w1) = 0w1

  val show = Service.send

  (* The latest picture once the instant has come.  A message that waits is taken even
     after the instant, so a stream of them would put it off without end if the instant
     were not looked at before each. *)
  fun latest (inbox, picture, until) =
    if Time.reached until then picture
    else
      case Process.receiveBy (inbox, until) of
        SOME picture => latest (inbox, picture, until)
      | NONE => picture

  fun scan ({row1, row2, row3, row4, row5, col1, col2, col3, col4, col5}, inbox) =
    let
      val rows = Vector.fromList [row1, row2, row3, row4, row5]
      val cols = Vector.fromList [col1, col2, col3, col4, col5]

      (* A row is dark again before the columns change, so that no LED shows what is
         meant for another row. *)
      fun turn (shown, next, y) =
        if y = side then turn (next, next, 0)
        else
          let
            val row = Vector.sub (rows, y)
            val () = Vector.appi (fn (x, col) => Pin.set (col, not (lit (shown, y, x)))) cols
            val () = Pin.set (row, true)
            val next = latest (inbox, next, Time.deadline (Time.fromMilliseconds 3))
          in
            Pin.set (row, false);
            turn (shown, next, y + 1)
          end
    in
      turn (0w0, 0w0, 0)
    end
end
