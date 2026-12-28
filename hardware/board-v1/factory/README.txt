Signed off by its owner in Cuprio. Check pin functions, ratings and the factory's rules before ordering.
Arbiter Board r13: manufacturing files for JLCPCB
Made with Cuprio on 2026-12-28.

80 x 60 mm, 4 layers, 1.6 mm, HASL, green mask.

How to order
  Upload the Gerber zip on the quote page. For assembly, add the BOM and the pick-and-place (CPL) file when asked.
  https://cart.jlcpcb.com/quote

The board fits JLCPCB's standard process (JLCPCB's PCB capabilities page, October 2026).

Fabrication/  What makes the bare board.
  Arbiter-Board-r13-gerbers.zip      Gerber X2 and Excellon drills, as JLCPCB takes them (start here)
  Arbiter-Board-r13-ipc2581.xml      IPC-2581 rev C: the whole board in one file, stack-up, copper, drills, parts and netlist
  Arbiter-Board-r13-odb.tgz          ODB++ v8.1 job, for CAM tools that read it
  Arbiter-Board-r13-netlist.ipc      IPC-D-356A netlist, for the fab's electrical test
  Arbiter-Board-r13-fabrication.pdf  Fabrication drawing: dimensions, drill table, stack-up, notes
  Arbiter-Board-r13-stackup.txt      Stack-up: layers, copper, dielectrics, finish, impedance
  Arbiter-Board-r13-outline.dxf      Outline and mounting holes (DXF R12), for the enclosure

Assembly/  What puts the parts on.
  Arbiter-Board-r13-BOM.csv         BOM in JLCPCB's columns, with LCSC part numbers (start here)
  Arbiter-Board-r13-CPL.csv         Pick-and-place in JLCPCB's format, rotations matched to their library
  Arbiter-Board-r13-ibom.html       Interactive BOM: find each part on the board, tick it off as placed
  Arbiter-Board-r13-assembly.pdf    Assembly drawings, a page per side
  Arbiter-Board-r13-stencil.txt     Stencil: thickness, apertures, what prints poorly, fiducials
  Arbiter-Board-r13-testpoints.csv  Test points and probe targets, net by net, with sides
  Arbiter-Board-r13-testpoints.txt  Test point report: coverage and what nothing reaches

Documentation/  What describes it.
  Arbiter-Board-r13-layers.pdf      Every layer as its Gerber draws it, and a drill map
  Arbiter-Board-r13-statistics.txt  Board statistics: size, parts, pads, vias, smallest features
  Arbiter-Board-r13-drc.txt         Design rule check: the rules, and every finding

Positions in every file are in mm from the board's bottom-left corner, y up, as in the Gerbers.

Release package mk8bim1ke1e1p
