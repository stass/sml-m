(** The off switches of the compiler's optional optimizations, for the tests
    that build a program without them. *)

(** Every function emitted, equal ones too. *)
val emit_every : Driver.options

(** Most of the off switches, each alone: every switch a chain, the blocks in SSA
   order, each loop's test above it, every function emitted, every full
   application of a function that builds a closure two calls, every call
   through a value left a call through it, every switch on a known constant
   or a negated comparison kept unfolded, every value moved to where it is
   used, every ref an object, each rule of a match making its own loads and
   content checks of bit patterns, every value computed where it is used, all work
   where the program does it, every jump to a jump kept, every loop's test where the
   loop has it, no range of an integer used, and every first test in the
   function called. *)
val alone : (string * Driver.options) list

(** Those that [alone] leaves to the builds that differential.ml makes of several
    choices: functions as code, copies of calls, a comparison and its branch in
    one instruction, a constant in an addition, and an element's operands in
    place. *)
val also_alone : (string * Driver.options) list

(** Every switch of both lists off at once. *)
val together : string * Driver.options
