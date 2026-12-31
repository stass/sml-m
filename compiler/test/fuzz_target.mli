(** A fuzz target of a reader, as a case of its test.

    A run of the tests draws the target's count of inputs from its seed, the same every
    time.  In the long run of [make soak] [QCHECK_LONG] is set, and it draws a hundred
    times as many; [SOAK_SEED], a number, has it draw others. *)

(** [case ~name ~count ~seed ~print gen property]: [property] holds of [count] inputs drawn
    from [gen] by [seed]; [print] shows an input that breaks it. *)
val case :
  name:string ->
  count:int ->
  seed:int ->
  print:('a -> string) ->
  'a QCheck2.Gen.t ->
  ('a -> bool) ->
  unit Alcotest.test_case
