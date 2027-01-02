(* Project_needs: see project_needs.mli. *)

let requests (manifest : Manifest.t) ~kinds devices =
  Toml_table.judged (fun () ->
      let of_class (stated : Manifest.process_class) devices =
        (stated.name, stated.table, devices)
      in
      let classes = List.map2 of_class manifest.classes devices in
      let all = Taken_device.of_classes classes ~kinds in
      (* The requests of the devices that a table of its own states, and the devices of
         every other kind. *)
      let of_table is_stated_here least_line requests =
        let taken, others = List.partition is_stated_here all in
        List.iter
          (fun ({ field; kind; _ } as device : Taken_device.t) ->
            let header, line = least_line device in
            Device_table.refuse_misplaced manifest.devices field ~kind:kind.name ~header ~line)
          taken;
        requests ~taken ~others
      in
      let of_radio =
        of_table Bluetooth_needs.is_stated_here Bluetooth_needs.least_line
          (Bluetooth_needs.requests manifest.bluetooth)
      in
      let kept =
        of_table Store_needs.is_stated_here Store_needs.least_line (Store_needs.requests manifest.store)
      in
      let is_elsewhere device = Bluetooth_needs.is_stated_here device || Store_needs.is_stated_here device in
      let in_devices = List.filter (fun device -> not (is_elsewhere device)) all in
      of_radio @ kept @ Device_table.requests manifest.devices in_devices)

let settings (manifest : Manifest.t) = Bluetooth_needs.settings manifest.bluetooth
