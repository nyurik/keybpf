//! HID++ transport over the keyboard's `/dev/hidraw*` node.

use std::error::Error;
use std::fs::{self, File, OpenOptions};
use std::future::pending;
use std::io::{ErrorKind, Read as _, Write as _};
use std::os::unix::fs::OpenOptionsExt as _;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::thread::sleep;
use std::time::Duration;

use anyhow::{Context as _, Result, bail};
use async_trait::async_trait;
use futures_lite::future::yield_now;
use hidpp::channel::RawHidChannel;

const VENDOR: u16 = 0x046d;
const PRODUCT: u16 = 0xb359;
/// The same IDs on the Bluetooth bus, as the kernel prints them.
const HID_ID: &str = "HID_ID=0005:0000046D:0000B359";
const POLL_INTERVAL: Duration = Duration::from_millis(2);

type IoResult = Result<usize, Box<dyn Error + Sync + Send>>;

pub struct Hidraw {
    file: File,
    connected: AtomicBool,
}

impl Hidraw {
    pub fn open() -> Result<Self> {
        let path = find()?;
        let file = OpenOptions::new()
            .read(true)
            .write(true)
            .custom_flags(libc::O_NONBLOCK)
            .open(&path)
            .with_context(|| format!("cannot open {} (try sudo)", path.display()))?;
        Ok(Self {
            file,
            connected: AtomicBool::new(true),
        })
    }
}

/// Finds the keyboard by ID because its node number changes on every connect.
fn find() -> Result<PathBuf> {
    for entry in fs::read_dir("/sys/class/hidraw").context("cannot list hidraw devices")? {
        let entry = entry?;
        // Unreadable means the device has just disconnected
        let uevent = fs::read_to_string(entry.path().join("device/uevent")).unwrap_or_default();
        if uevent.lines().any(|line| line == HID_ID) {
            return Ok(Path::new("/dev").join(entry.file_name()));
        }
    }
    bail!("ERGO K860 is not connected over Bluetooth")
}

#[async_trait]
impl RawHidChannel for Hidraw {
    fn vendor_id(&self) -> u16 {
        VENDOR
    }

    fn product_id(&self) -> u16 {
        PRODUCT
    }

    async fn write_report(&self, src: &[u8]) -> IoResult {
        Ok((&self.file).write(src)?)
    }

    /// Runs on the channel's own thread, so sleeping is fine. It must yield between attempts for
    /// the channel to be able to close.
    async fn read_report(&self, buf: &mut [u8]) -> IoResult {
        loop {
            match (&self.file).read(buf) {
                Err(e) if e.kind() == ErrorKind::WouldBlock => sleep(POLL_INTERVAL),
                Err(e) if matches!(e.raw_os_error(), Some(libc::EIO | libc::ENODEV)) => {
                    // Disconnected: the trait requires never returning
                    self.connected.store(false, Ordering::Relaxed);
                    pending::<()>().await;
                }
                result => return Ok(result?),
            }
            yield_now().await;
        }
    }

    fn is_connected(&self) -> bool {
        self.connected.load(Ordering::Relaxed)
    }

    /// Over Bluetooth, the K860 only has the long report.
    fn supports_short_long_hidpp(&self) -> Option<(bool, bool)> {
        Some((false, true))
    }

    async fn get_report_descriptor(&self, _buf: &mut [u8]) -> IoResult {
        Err("unused because `supports_short_long_hidpp` is known".into())
    }
}
