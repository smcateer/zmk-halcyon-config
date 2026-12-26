# Hardware

A description of my HID/ergo setup - equipment and physical configuration.

![Halcyon Kyria keyboard half next to the ProtoArc EM06 trackball](../docs/images/kyria-em06.webp)

## How I got here

It started with a wrist injury. I bought an ergonomic keyboard. That seemed a fairly proportionate response at the time.

I worked my way through the Microsoft Natural Ergonomic Keyboard 4000, the Sculpt and the Surface Ergonomic Keyboard. Somewhere along the way I added a Logitech vertical mouse.

The first split was a ZSA Voyager. Being able to put my hands wherever I liked, at whatever angle I liked, turned out to be quite liberating (see [Other stuff](#other-stuff) below for how far I took this). I also started typing APTMAK on the Voyager. My [first crack at the Kyria layout](https://github.com/smcateer/zmk-halcyon-config/commit/d1ffc2f) was basically a copy of [my Voyager layout](https://configure.zsa.io/voyager/layouts/OwgPr/latest/0).

## Dongle

This is the logical centre of the setup, so I'll start here. The dongle I use is a [Halcyon Wireless USB C Dongle](https://splitkb.com/products/halcyon-wireless-usb-c-dongle) running ZMK. Both the keyboard and trackball connect to this by Bluetooth. I can take the whole shebang to the office and as far as the computer is concerned I've plugged in a USB keyboard and mouse. The [plumbing](plumbing.md) involved in achieving this is somewhat more elaborate.

## Keyboard

My keyboard is a [Halcyon Kyria](https://splitkb.com/collections/keyboard-kits/products/halcyon-kyria?variant=50385483497819).

* low profile (choc v1, pro red switches)
* column staggered
* 6x3+7 layout (two rows of thumb keys, 2 upper and 5 lower)
* upper thumb keys [raised 4mm](https://3dkeycap.com/products/choc-risers-adapters-10-pack?variant=44198027460866) so they can be hit without the lower thumb keys getting in the way
* MX spaced
* LDSA caps (blank, black)
* rotary encoder on both halves
* custom plates: powder coated steel bottom plates, and anodized aluminium top plates (from JLC)
* coin cell batteries

### All thumbs

Compared to a lot of split ergo keyboards, the Kyria has a lot of thumb keys - 14. My layout and preferred way of accessing layers require lots of thumbs. On the Voyager I was continuously frustrated with the setup - even resorting to a ["cornager" configuration](https://www.printables.com/make/3198916).

My typing [layout](layout.md#typing) ([APTMAK](https://github.com/Apsu/aptmak)) has `E` on a thumb as well as `space` and `backspace`. Additionally, I *hate* chording to access layers through tap-hold dual action keys (especially on typing keys, i.e. `E` and `space`). My preferred method is to have dedicated one-shot layer keys (which also allow holding for typing multiple characters). With 4 layers, that's already 7 keys which is more than most split ergo keyboards. Is 14 too many? Possibly. 🤣

### Rotary encoders

I didn't put much thought into the [encoders](layout.md#turning-things) when I bought the Kyria, but I wouldn't be without them now. They offer a mode of input very well suited to certain types of operation.

An example is virtual workspace selection. I use 5 virtual desktops. With an encoder I can

* very rapidly flick 2 desktops left, or
* move 3 right and then reverse one left because I overshot, or
* go all the way to the right

A few other things just feel *right* with an encoder.

* Alt-Tabbing to an app
* Ctrl-Tabbing to open tabs
* Scrolling
* Moving the caret along text

## Trackball

I went from a vertical mouse to an Elecom HUGE Plus trackball and then the [ProtoArc EM06](layout.md#rolling-things). The particularly neat thing about the current setup is that the EM06 also pairs with the dongle. This allows me to have the mouse participate in the keymap just like any other part of the keyboard.

* I could have layers activated on the keyboard change the mouse button or trackball outputs (something I still want to play with)
* buttons on the mouse can activate layers on the keyboard
* combos of mousekeys (or anything else you can do with a key) are possible

The other thing I really enjoy about a trackball is that it's always where you left it - as opposed to a mouse that you need to go looking for each time you want to use it.

## Other stuff

These bits aren't really part of this configuration, but I'll mention them in passing here. At home I've got the following setup.

* a La-Z-Boy with the keyboard halves mounted to the armrests
* the trackball just off the side of the right half of the keyboard
* a 75" TV mounted on a wall about 2m away from my head

It's an amazing setup, and I don't think I could ever go back to a desk setup. When I do need to go to the office, the Kyria and the EM06 come with me and the Kyria is attached to [these stands](https://www.amazon.com.au/UGREEN-Magnetic-Adjustable-Aluminum-Compatible/dp/B0C22V8WSF/ref=asc_df_B0C22V8WSF).

## Switch stems

I’m experimenting with custom Choc switch stems. The idea is to create reduced travel and possibly also enable keycap angling at the stem. I'll post a link here when/if it works out.

[How I use it](layout.md) · [How it all connects](plumbing.md)
