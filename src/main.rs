//! Changes settings held by a keyboard, then exits. Supports the Logitech ERGO K860.

mod hidraw;

use std::sync::Arc;
use std::thread::sleep;
use std::time::Duration;

use anyhow::{Context as _, Result, ensure};
use clap::{Parser, Subcommand, ValueEnum};
use futures_lite::future::block_on;
use hidpp::channel::HidppChannel;
use hidpp::device::Device;
use hidpp::feature::CreatableFeature;
use hidpp::feature::fn_inversion::{FnInversionMultiHostFeature, FnInversionState};
use hidpp::feature::hosts_info::{HostIndex, HostsInfoFeature};
use hidpp::feature::reprog_controls::control_ids::FN_INVERSION_HOT_KEY;
use hidpp::feature::reprog_controls::{CidReportingChange, ReprogControlsFeature};

/// HID++ index a directly connected device uses for itself.
const SELF_INDEX: u8 = 0xff;
/// `CONTROLS_INDEX` in `bpf/fn_media.h`.
const BPF_CONTROLS_INDEX: u8 = 0x0a;
const CONNECT_ATTEMPTS: u8 = 5;
const RETRY_DELAY: Duration = Duration::from_millis(500);

#[derive(Parser)]
#[command(version, about)]
struct Cli {
    #[command(subcommand)]
    command: Command,
}

#[derive(Subcommand)]
enum Command {
    /// Show current settings
    Status,
    /// Enable or disable the Fn-lock key
    FnLockKey { state: KeyState },
    /// Choose what the F-row does without Fn
    FRow { mode: FRowMode },
}

#[derive(Clone, Copy, PartialEq, Eq, ValueEnum)]
enum KeyState {
    On,
    Off,
}

#[derive(Clone, Copy, PartialEq, Eq, ValueEnum)]
enum FRowMode {
    /// F1-F12
    Keys,
    /// Brightness, volume, and other printed functions
    Media,
}

fn main() -> Result<()> {
    let command = Cli::parse().command;
    block_on(run(command))
}

async fn run(command: Command) -> Result<()> {
    let channel = HidppChannel::from_raw_channel(hidraw::Hidraw::open()?).await?;
    let mut device = connect(Arc::new(channel)).await?;
    match command {
        Command::Status => status(&mut device).await,
        Command::FnLockKey { state } => set_fn_lock_key(&mut device, state).await,
        Command::FRow { mode } => set_f_row(&mut device, mode).await,
    }
}

/// Retries because udev runs this right after a connect, when the keyboard may not answer yet.
async fn connect(channel: Arc<HidppChannel>) -> Result<Device> {
    let mut attempt = 1;
    loop {
        match Device::new(Arc::clone(&channel), SELF_INDEX).await {
            Ok(device) => return Ok(device),
            Err(e) if attempt == CONNECT_ATTEMPTS => {
                return Err(e).context("keyboard does not respond");
            }
            Err(_) => attempt += 1,
        }
        sleep(RETRY_DELAY);
    }
}

/// Looks up a feature, returning it with its index in this firmware.
async fn feature<F: CreatableFeature>(device: &mut Device) -> Result<(Arc<F>, u8)> {
    let info = device
        .root()
        .get_feature(F::ID)
        .await?
        .with_context(|| format!("keyboard has no feature {:#06x}", F::ID))?;
    Ok((device.add_feature(info.index), info.index))
}

async fn status(device: &mut Device) -> Result<()> {
    let (controls, index) = feature::<ReprogControlsFeature>(device).await?;
    let key = controls.get_cid_reporting(FN_INVERSION_HOT_KEY).await?;
    let (f_row, _) = feature::<FnInversionMultiHostFeature>(device).await?;
    let f_row = f_row.get_global_fn_inversion(HostIndex::Current).await?;

    println!("Fn-lock key: {}", if key.diverted { "off" } else { "on" });
    let media = f_row.state == FnInversionState::On;
    println!("F-row:       {}", if media { "media" } else { "keys" });
    if index != BPF_CONTROLS_INDEX {
        println!("Fn+arrows:   unsupported firmware, set CONTROLS_INDEX to {index:#04x}");
    }
    Ok(())
}

async fn set_fn_lock_key(device: &mut Device, state: KeyState) -> Result<()> {
    let (controls, _) = feature::<ReprogControlsFeature>(device).await?;
    // A diverted key is only reported to vendor software. None is listening, so it does nothing.
    let divert = state == KeyState::Off;
    let change = CidReportingChange {
        diverted: Some(divert),
        persistently_diverted: Some(divert),
        ..Default::default()
    };
    controls
        .set_cid_reporting(FN_INVERSION_HOT_KEY, change)
        .await?;
    let after = controls.get_cid_reporting(FN_INVERSION_HOT_KEY).await?;
    ensure!(after.diverted == divert, "keyboard ignored the change");
    Ok(())
}

async fn set_f_row(device: &mut Device, mode: FRowMode) -> Result<()> {
    // Some Logitech firmware ignores writes addressed to `HostIndex::Current`
    let (hosts, _) = feature::<HostsInfoFeature>(device).await?;
    let host = hosts.get_feature_info().await?.current_host;
    let (f_row, _) = feature::<FnInversionMultiHostFeature>(device).await?;
    let wanted = FnInversionState::from(mode == FRowMode::Media);
    f_row.set_global_fn_inversion(host, wanted).await?;
    let after = f_row.get_global_fn_inversion(host).await?;
    ensure!(after.state == wanted, "keyboard ignored the change");
    Ok(())
}

#[cfg(test)]
mod tests {
    use clap::CommandFactory as _;

    use super::*;

    #[test]
    fn cli_is_valid() {
        Cli::command().debug_assert();
    }
}
