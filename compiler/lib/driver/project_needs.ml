(* Project_needs: see project_needs.mli. *)

let requests (manifest : Manifest.t) ~kinds devices =
  Toml_table.judged (fun () ->
      let of_class (stated : Manifest.process_class) devices =
        (stated.name, stated.table, devices)
      in
      let classes = List.map2 of_class manifest.classes devices in
      let taken, others =
        List.partition Bluetooth_needs.is_stated_here (Taken_device.of_classes classes ~kinds)
      in
      List.iter
        (fun ({ field; kind; _ } as device : Taken_device.t) ->
          let header, line = Bluetooth_needs.least_line device in
          Device_table.refuse_misplaced manifest.devices field ~kind:kind.name ~header ~line)
        taken;
      let of_radio = Bluetooth_needs.requests manifest.bluetooth ~taken ~others in
      of_radio @ Device_table.requests manifest.devices others)

let settings (manifest : Manifest.t) = Bluetooth_needs.settings manifest.bluetooth
