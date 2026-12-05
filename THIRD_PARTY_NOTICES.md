# Licensing and third-party material

The repository's original code, original documentation, and original hardware design files are offered under the root **MIT License**, to the extent their respective contributors have authority to license them. The repository's public visibility does not override third-party copyrights, trademarks, patents or datasheet redistribution terms.

The following bundled material is **not relicensed** by the root MIT license:

- `firmware/lib/Ethernet/`: the Arduino Ethernet library, credited to its upstream authors (see `firmware/lib/Ethernet/AUTHORS` and upstream source headers). Existing upstream notices and their license terms continue to apply. Do not remove upstream notices.
- `hardware/component-database/datasheets/`: vendor datasheets are provided for component identification; copyright and redistribution rights remain with their publishers. Do not assume the MIT license covers these documents.
- `hardware/component-database/3dmodels/`, `hardware/kicad/3dmodels/`, bundled 3D models, custom footprint/symbol libraries or vendor-sourced assets: determine the rights of each third-party model before redistribution or reuse. The MIT grant only applies to original project work.
- Third-party CAD/PCB utility exports and vendor component identifiers remain subject to relevant upstream licensing and trademarks.
- `releases/` contains compiled firmware artifacts, subject to all applicable source-component licenses. The public OTA verification key may be distributed; **the private OTA signing key must never be published**.

This notice does not claim that every bundled third-party asset has been cleared for public redistribution. For a fully audited open-source hardware release, review the manufacturer-supplied datasheet and model files individually and replace or remove any files whose licenses do not permit redistribution. Hardware production clearance is also independent of software copyright licensing; see `hardware/docs/NOT_FOR_PRODUCTION_HOLD.txt`.

If a copyright holder identifies an incorrectly included third-party asset, the project should remove or replace it and document its provenance.
