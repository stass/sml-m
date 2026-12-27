(* Button: the presses of a button, by looks at it a hundredth of a second or so
   apart.  Its contacts bounce: for some thousandths of a second they close and open
   several times, at a press and as it is let go.  So the button counts as down once
   two looks in a row have found it down, and as up once two have found it up. *)
structure Button :> sig
  (* What a program keeps of one button from look to look. *)
  type state

  (* A button that nobody holds, the first state. *)
  val released : state

  (* The state after a look, which found the button down or not. *)
  val step : state * bool -> state

  (* True in the state of the one look that made the button count as down, and in no
     other, however long it is held. *)
  val pressed : state -> bool

  (* True while a button between its pin and ground joins the two, bounces and all.
     The pin's line says pull = "up". *)
  val down : Pin.input -> bool
end = struct
  (* What the button counts as, and in Closing and Opening one look that found the
     other. *)
  datatype state = Up | Closing | Pressed | Held | Opening

  val released = Up

  fun step (Up, true) = Closing
    | step (Closing, true) = Pressed
    | step (_, true) = Held
    | step (Pressed, false) = Opening
    | step (Held, false) = Opening
    | step (_, false) = Up

  fun pressed state = case state of Pressed => true | _ => false

  fun down button = not (Pin.read button)
end
