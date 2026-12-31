(* generated_programs: writes well-typed random programs (Program_gen), with
   floats, and with objects in half of them, one to a file, for a check that
   compares two compilers on their texts.

     generated_programs SEED COUNT DIRECTORY

   DIRECTORY/generated_NNNN.sml, from 0001; the same seed gives the same texts. *)

let programs ~seed ~count =
  QCheck2.Gen.(
    generate ~n:count
      ~rand:(Random.State.make [| seed |])
      (let* objects = bool in
       Program_gen.generate ~floats:true ~objects))

let () =
  match Sys.argv with
  | [| _; seed; count; directory |] ->
      List.iteri
        (fun index (generated : Program_gen.t) ->
          let name = Printf.sprintf "generated_%04d.sml" (index + 1) in
          let path = Filename.concat directory name in
          Out_channel.with_open_bin path (fun channel ->
              output_string channel (Pretty.program generated.program)))
        (programs ~seed:(int_of_string seed) ~count:(int_of_string count))
  | _ ->
      prerr_endline "usage: generated_programs SEED COUNT DIRECTORY";
      exit 2
