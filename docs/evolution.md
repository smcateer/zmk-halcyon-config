# How I got here

It started with a wrist injury. I bought an ergonomic keyboard. That seemed a fairly proportionate response at the time.

I worked my way through the Microsoft Natural Ergonomic Keyboard 4000, the Sculpt and the Surface Ergonomic Keyboard. Somewhere along the way I added a Logitech vertical mouse.

## Two halves

With the ZSA Voyager I could decide how far apart my hands should be and which way each half should face. At one point I mounted the halves on the arms of a La-Z-Boy. I’d also moved the screen away from my face by using a TV on the wall.

I started using APTMAK on the Voyager. My [first Kyria layout](https://github.com/smcateer/zmk-halcyon-config/commit/d1ffc2f9879c7b0fda2c8acfa3c82042ad1d39f6) was an attempt to [reproduce it](https://configure.zsa.io/voyager/layouts/OwgPr/latest/0). Changing the physical keyboard was quite enough to be getting on with.

## Two hands

I tried an Elecom HUGE Plus, then the ProtoArc EM06. I spend enough time with my right hand on the trackball that it seemed worth designing for that position explicitly.

I spend a fair bit of time with my left hand on the keyboard and my right on the trackball. Cut, copy, paste, undo and redo are all on the left side of NAV. I can select something with the trackball and do something with it without shifting either hand.

Then I [connected the trackball to the Kyria dongle](https://github.com/smcateer/zmk-halcyon-config/commit/2718300527f6309e11394355c7f21212d5fca7e8). Now I can change what the left half does with a button on the trackball. I particularly like being able to click into a spreadsheet, switch to [mirrored numbers](trackball.md#mirrored-numbers) and enter a column of figures without moving my hands.

## Where next?

Apparently I’m now designing [bits of the switches](hardware.md#switch-stems). On the firmware side I’d like to try holding NAV and flicking the ball to issue a command. The interesting question is how often I’d do it by accident.
