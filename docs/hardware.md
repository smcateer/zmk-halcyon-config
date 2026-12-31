# Hardware

A description of my HID/ergo setup - equipment and physical configuration.

![Halcyon Kyria keyboard half next to the ProtoArc EM06 trackball](../docs/images/kyria-em06.webp)

## How I got here

It started with a wrist injury while riding my bike to a Hawthorn/Essendon game. After experiencing some wrist discomfort during long typing sessions, I decided to try an ergonomic keyboard.

I worked my way through the Microsoft Natural Ergonomic Keyboard 4000, the Sculpt and the Surface Ergonomic Keyboard. On the mouse front, I also switched to a Logitech vertical mouse.

My first split keyboard was a ZSA Voyager. The switch so fully offered a heap of opportunities (layout freedom, ability to position the halves however I like) and challenges (switch to colstagger, and moving away from QWERTY). (See [Other stuff](#other-stuff) below for how far I took this). I also started typing APTMAK on the Voyager.

I got a bit frustrated with the lack of thumb keys on the Voyager, even resorting to some [extreme measures](https://www.printables.com/make/3198916) to twist it into something that works better for me.

Ultimately that led me to my current setup with the Kyria (see below).

## Dongle

This is the logical centre and the brains of the setup, so I'll start here. The dongle I use is a [Halcyon Wireless USB C Dongle](https://splitkb.com/products/halcyon-wireless-usb-c-dongle) running ZMK. Both the keyboard and trackball connect to this by Bluetooth. I can take the whole kit to the office with me (dealing with the odd looks) and as far as the computer is concerned I've plugged in a USB keyboard and mouse. The [plumbing](plumbing.md) involved in achieving this is a fairly customized part of the setup.

## Keyboard

My keyboard is a [Halcyon Kyria](https://splitkb.com/collections/keyboard-kits/products/halcyon-kyria?variant=50385483497819).

* low profile (choc v1, pro red switches)
* column staggered
* 50 key (6x3+7) layout
* upper thumb keys [raised 4mm](https://3dkeycap.com/products/choc-risers-adapters-10-pack?variant=44198027460866) so they can be hit without the lower thumb keys getting in the way
* MX spaced
* LDSA caps (blank, black)
* a rotary encoder on both halves
* custom plates (both from JLC):
    * black powder coated steel bottom plates (good for magsafe mounting), and
    * black anodized aluminium top plates 
* coin cell batteries

Switches:
* I started off with browns on the Voyager - too heavy after trying other switches
* I tried nocturnals but they were a little light and the silencing just makes them feel too mushy
* Pro reds feel pretty right to me - a happy medium
* I am thinking about giving purpz a try as I think I could do slightly ligher than the pro reds
* I am currently experimenting with customizing the switches to have less actuation and bottom-out travel - I'll add more info here when/if I get that working.

### All thumbs

Compared to a lot of split ergo keyboards, the Kyria has *a lot* of thumb keys - 7 on each side arranged as 2 upper and 5 lower keys.

My typing [layout](layout.md#typing) ([APTMAK](https://github.com/Apsu/aptmak)) has <kbd>E</kbd> on a thumb as well as <kbd>Space</kbd> and <kbd>Backspace</kbd>. Additionally, I *hate* chording to access layers through tap-hold dual action keys (especially on typing keys, i.e. <kbd>E</kbd> and <kbd>Space</kbd>). My preferred method is to have dedicated one-shot layer keys (which also allow holding for typing multiple characters). With 4 layers accessible from the thumbs, that's already 7 keys which is more than most split ergo keyboards. 

10 of the thumb keys on the Kyria are easily reachable (adjacent to home), while the other 4 are a stretch and I don't have them assigned to anything that I use in fluid typing.

### Rotary encoders

I didn't put much thought into the [encoders](layout.md#encoders) when I bought the Kyria, I just knew I didn't want screens of trackpads and defaulted to encoders. But I wouldn't be without them now. They offer a mode of input very well suited to certain types of interaction.

An example is virtual workspace selection. I use 5 virtual desktops arrayed horizontally. With an encoder I can

* very rapidly flick 2 desktops left, or
* move 3 right and then reverse one left because I overshot, or
* go all the way to the right

A few other things just feel *right* with an encoder.

* Switching to an app with <kbd>Alt</kbd>+<kbd>Tab</kbd>
* Switching between open tabs with <kbd>Ctrl</kbd>+<kbd>Tab</kbd>
* Scrolling
* Moving the caret along text

## Trackball

I went from regular mouses, to a Logitech vertical mouse to an Elecom HUGE Plus trackball and shortly after that to the [ProtoArc EM06](layout.md#trackball-integration). The particularly neat thing about the current setup is that the EM06 also pairs with the dongle as an extension of the keyboard setup. This allows me to have the mouse participate in the keymap just like any other part of the keyboard.

* mouse buttons can have different outputs depending on layers selected on the keyboard
* buttons on the mouse can activate layers on the keyboard
* combos of mousekeys (or tap/holds or anything else you can do with a key) are possible

The other thing I really enjoy about a trackball is that it's always where you left it - as opposed to a mouse that you need to go looking/fumbling for each time you want to use it. Eyes up.

## Other stuff

These bits aren't really part of the HID configuration, but I'll mention them in passing here. At home I've got the following setup:

* a La-Z-Boy with the keyboard halves mounted to the armrests
* the trackball just off the side of the right half of the keyboard
* a 75" TV mounted on a wall about 2m away from my head

It's an amazing setup, and I don't think I could ever go back to sitting at a desk fulltime. When I do go to the office, the Kyria and the EM06 come with me and the Kyria gets mounted on [these stands](https://www.amazon.com.au/UGREEN-Magnetic-Adjustable-Aluminum-Compatible/dp/B0C22V8WSF/ref=asc_df_B0C22V8WSF).