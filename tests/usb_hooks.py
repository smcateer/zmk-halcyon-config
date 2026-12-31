"""Compile the actual fork USB submission and completion paths with a fake endpoint."""
import os
import subprocess
import tempfile
from pathlib import Path

text=(Path(os.environ["ZMK_APP"])/"src/usb_hid.c").read_text()
code="""
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
enum { USB_DC_SUSPEND, USB_DC_ERROR, USB_DC_RESET, USB_DC_DISCONNECTED,
       USB_DC_UNKNOWN, USB_DC_CONFIGURED };
struct device;
static int bus=USB_DC_CONFIGURED, token=1, pending, writes, completed, reject;
#define zmk_usb_get_status() bus
#define usb_wakeup_request() 0
#define k_cycle_get_32() 5
#define k_sem_take(s,t) (token ? (token=0) : -EAGAIN)
#define k_sem_give(s) (token=1)
#define hid_int_ep_write(d,r,n,p) ((void)(r),(void)(n),writes++,reject)
void zmk_hid_tx_start(uint32_t t) { assert(!pending && t==5); pending=1; }
void zmk_hid_tx_cancel(void) { pending=0; }
void zmk_hid_tx_complete(void) { completed+=pending; pending=0; }
"""
a=text.index("void zmk_usb_hid_abort_pending(")
b=text.index("static void in_ready_cb(",a)
code+=text[a:text.index("\n}",b)+3]
code+=text[text.index("static int zmk_usb_hid_send_report("):text.index("int zmk_usb_hid_send_keyboard_report(")]
code+="""
int main(void) {
    assert(!zmk_usb_hid_send_report(NULL,0) && pending);
    assert(zmk_usb_hid_send_report(NULL,0)==-EAGAIN && writes==1 && pending);
    in_ready_cb(NULL);
    assert(completed==1 && token && !pending);
    reject=-EIO;
    assert(zmk_usb_hid_send_report(NULL,0)==-EIO && token && !pending);
    reject=0;
    assert(!zmk_usb_hid_send_report(NULL,0));
    bus=USB_DC_RESET;
    zmk_usb_hid_abort_pending();
    assert(!pending && token && completed==1);
    assert(zmk_usb_hid_send_report(NULL,0)==-ENODEV);
    bus=USB_DC_CONFIGURED;
    assert(!zmk_usb_hid_send_report(NULL,0));
    in_ready_cb(NULL);
    assert(completed==2 && writes==4);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/"usb"
    subprocess.run(["cc","-std=c11","-Wall","-Werror","-x","c","-","-o",exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
print("HID timeout, attribution, failed write and reset recovery passed")
