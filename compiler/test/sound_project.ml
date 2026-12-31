(* Sound_project: see the interface. *)

let library : Libraries.shipped =
  { name = "sound";
    source =
      "structure Sound :> sig\n\
      \  type sound\n\
      \  val rest : int -> sound\n\
      \  val length : sound -> int\n\
      \  val byte : sound * int -> int\n\
       end = struct\n\
      \  datatype sound = Rest of int | Recording of bytes\n\
      \  fun rest count = Rest count\n\
      \  fun length (Rest count) = count\n\
      \    | length (Recording bytes) = Bytes.length bytes\n\
      \  fun byte (Rest _, _) = 0\n\
      \    | byte (Recording bytes, i) = U8.toInt (Bytes.sub (bytes, i))\n\
       end\n";
    project_file = None }

let absent ~path:_ ~limit:_ : Libraries.file = Absent

let libraries =
  let read (manifest : Manifest.t) = Libraries.read absent ~shipped:[ library ] manifest.libraries in
  match Result.bind (Manifest.read ~path:"p.toml" "libraries = [\"sound\"]\n") read with
  | Ok libraries -> libraries
  | Error { Toml_table.text = text; _ } -> failwith text

let project_file lines = "libraries = [\"sound\"]\n[sounds]\n" ^ lines

let read ?(shipped = [ library ]) ~files (manifest : Manifest.t) =
  let reader ~path ~limit : Libraries.file =
    match List.assoc_opt path files with
    | None -> Absent
    | Some text when String.length text > limit -> Refused "it is larger than the limit"
    | Some text -> Contents text
  in
  Result.bind (Libraries.read reader ~shipped manifest.libraries) (fun libraries ->
      Sound_table.converted ~libraries reader manifest.sounds
      |> Result.map (fun sounds -> (libraries, sounds)))
  |> Result.map_error (fun ({ text; place = _ } : Toml_table.refused) -> text)

let every_level ?(first = 0) count =
  Wav_files.mono_16 ~rate:16_000
    (List.init count (fun i -> ((first + i) * 131 mod 65_536) - 32_768))
