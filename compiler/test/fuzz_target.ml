let state seed =
  match Sys.getenv_opt "SOAK_SEED" with
  | None | Some "" -> [| seed |]
  | Some text -> (
    match int_of_string_opt text with
    | Some soak -> [| seed; soak |]
    | None -> failwith ("SOAK_SEED is no number: " ^ text))

let case ~name ~count ~seed ~print gen property =
  QCheck_alcotest.to_alcotest
    ~rand:(Random.State.make (state seed))
    (QCheck2.Test.make ~name ~count ~long_factor:100 ~print gen property)
