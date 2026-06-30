import argparse
import csv
import math
from pathlib import Path

import numpy as np


PI = math.pi


def design_prototype_filter(d=8, pass_ripple_db=0.4, stop_atten_db=60.0,
                            q_min=10, q_max=399, cutoff_step=1.0e-4):
    wp = (15.0 * PI) / (16.0 * d)
    ws = PI / d

    for q in range(q_min, q_max + 1):
        order = q * d
        n = np.arange(order, dtype=np.float64)
        center = (order - 1) / 2.0
        window = 0.5 - 0.5 * np.cos((2.0 * n + 1.0) * PI / order)

        cutoff = ws
        while cutoff > wp:
            x = n - center
            h = np.sin(x * cutoff) / (PI * x)
            h *= window

            dc = np.sum(h)
            hp = np.sum(h * np.exp(-1j * n * wp))
            hs = np.sum(h * np.exp(-1j * n * ws))
            pass_db = 20.0 * math.log10(abs(hp / dc))
            stop_db = 20.0 * math.log10(abs(hs / dc))

            if (pass_db > -pass_ripple_db) and (stop_db < -stop_atten_db):
                return {
                    "d": d,
                    "q": q,
                    "order": order,
                    "cutoff": cutoff,
                    "omega_pass": wp,
                    "omega_stop": ws,
                    "pass_db": pass_db,
                    "stop_db": stop_db,
                    "h": h,
                }

            cutoff -= cutoff_step

    raise RuntimeError("No prototype filter satisfied the requested constraints.")


def frequency_response(h, num_points=2048):
    n = np.arange(len(h), dtype=np.float64)
    omega = np.linspace(0.0, PI, num_points)
    response = np.empty(num_points, dtype=np.complex128)

    for i, w in enumerate(omega):
        response[i] = np.sum(h * np.exp(-1j * n * w))

    mag = np.abs(response)
    mag_db = 20.0 * np.log10(np.maximum(mag / max(mag[0], 1.0e-30), 1.0e-30))
    phase = np.unwrap(np.angle(response))
    group_delay = -np.gradient(phase, omega)
    return omega, mag_db, group_delay


def make_subband_filters(h, d):
    n = np.arange(len(h), dtype=np.float64)
    hk = np.zeros((d, len(h), 2), dtype=np.float64)
    for k in range(d):
        angle = 2.0 * PI * n * k / d
        hk[k, :, 0] = h * np.cos(angle)
        hk[k, :, 1] = h * np.sin(angle)
    return hk


def process_frame(ana_line, syn_line, hk, audio):
    d = hk.shape[0]
    order = hk.shape[1]
    frame_len = len(audio)

    ana_line[:order - 1] = ana_line[frame_len:frame_len + order - 1]
    ana_line[order - 1:order - 1 + frame_len] = audio

    ana_sub = np.zeros((d, frame_len, 2), dtype=np.float64)
    for k in range(d):
        hr = hk[k, :, 0]
        hi = hk[k, :, 1]
        for i in range(frame_len):
            segment = ana_line[i:i + order]
            ana_sub[k, i, 0] = np.sum(hr * segment)
            ana_sub[k, i, 1] = np.sum(hi * segment)

    syn_sub = np.zeros_like(ana_sub)
    syn_sub[:, ::d, :] = ana_sub[:, ::d, :]

    for k in range(d):
        syn_line[k, :order - 1, :] = syn_line[k, frame_len:frame_len + order - 1, :]
        syn_line[k, order - 1:order - 1 + frame_len, :] = syn_sub[k]

    out = np.zeros(frame_len, dtype=np.float64)
    for i in range(frame_len):
        total_r = 0.0
        for k in range(d):
            hr = hk[k, :, 0]
            hi = hk[k, :, 1]
            xr = syn_line[k, i:i + order, 0]
            xi = syn_line[k, i:i + order, 1]
            total_r += np.sum(hr * xr - hi * xi)
        out[i] = total_r * d

    return out


def run_analysis_synthesis_test(h, d=8, frame_len=1024, frames=12, fs=50000.0):
    n = np.arange(frame_len * frames, dtype=np.float64)

    # Multi-tone audio-like test signal within the 50 kHz sampling system.
    test = (
        0.45 * np.sin(2.0 * PI * 500.0 * n / fs)
        + 0.30 * np.sin(2.0 * PI * 1500.0 * n / fs)
        + 0.20 * np.sin(2.0 * PI * 4200.0 * n / fs)
        + 0.10 * np.sin(2.0 * PI * 9200.0 * n / fs)
    )

    out = run_subband_system(h, d, test, frame_len)

    # Ignore startup transient, then estimate integer delay by cross-correlation.
    start = 2 * frame_len
    ref = test[start:]
    y = out[start:]
    corr = np.correlate(y, ref, mode="full")
    lag = int(np.argmax(corr) - (len(ref) - 1))

    ref_aligned, y_aligned = align_by_lag(ref, y, lag)
    err = y_aligned - ref_aligned
    signal_power = float(np.mean(ref_aligned * ref_aligned))
    err_power = float(np.mean(err * err))
    raw_snr_db = 10.0 * math.log10(signal_power / max(err_power, 1.0e-30))

    gain = float(np.dot(ref_aligned, y_aligned) / max(np.dot(y_aligned, y_aligned), 1.0e-30))
    y_gain_corrected = y_aligned * gain
    gain_err = y_gain_corrected - ref_aligned
    gain_err_power = float(np.mean(gain_err * gain_err))
    gain_corrected_snr_db = 10.0 * math.log10(signal_power / max(gain_err_power, 1.0e-30))

    tone = 0.7 * np.sin(2.0 * PI * 1000.0 * n / fs)
    tone_out = run_subband_system(h, d, tone, frame_len)
    thd_db = estimate_thd_db(tone_out[start:], fs, 1000.0)

    return {
        "delay_samples": lag,
        "raw_snr_db": raw_snr_db,
        "gain_correction": gain,
        "gain_corrected_snr_db": gain_corrected_snr_db,
        "mse": err_power,
        "max_abs_error": float(np.max(np.abs(err))),
        "thd_db_1khz_reference": thd_db,
        "test_input": test,
        "test_output": out,
    }


def run_subband_system(h, d, signal, frame_len):
    hk = make_subband_filters(h, d)
    order = len(h)
    frames = len(signal) // frame_len
    ana_line = np.zeros(order - 1 + frame_len, dtype=np.float64)
    syn_line = np.zeros((d, order - 1 + frame_len, 2), dtype=np.float64)
    out = np.zeros(frames * frame_len, dtype=np.float64)

    for frame in range(frames):
        begin = frame * frame_len
        end = begin + frame_len
        out[begin:end] = process_frame(ana_line, syn_line, hk, signal[begin:end])

    return out


def align_by_lag(ref, y, lag):
    if lag >= 0:
        y_aligned = y[lag:]
        ref_aligned = ref[:len(y_aligned)]
    else:
        ref_aligned = ref[-lag:]
        y_aligned = y[:len(ref_aligned)]

    return ref_aligned, y_aligned


def estimate_thd_db(signal, fs, fundamental_hz):
    x = signal - np.mean(signal)
    window = np.hanning(len(x))
    spectrum = np.fft.rfft(x * window)
    freqs = np.fft.rfftfreq(len(x), 1.0 / fs)

    def bin_power(freq):
        idx = int(np.argmin(np.abs(freqs - freq)))
        lo = max(0, idx - 1)
        hi = min(len(spectrum), idx + 2)
        return float(np.sum(np.abs(spectrum[lo:hi]) ** 2))

    fundamental_power = bin_power(fundamental_hz)
    harmonic_power = 0.0
    harmonic = 2
    while harmonic * fundamental_hz < fs / 2.0:
        harmonic_power += bin_power(harmonic * fundamental_hz)
        harmonic += 1

    thd_ratio = math.sqrt(max(harmonic_power, 1.0e-30) / max(fundamental_power, 1.0e-30))
    return 20.0 * math.log10(thd_ratio)


def write_coeff_header(path, design):
    h = design["h"]
    with path.open("w", encoding="utf-8") as f:
        f.write("#ifndef _PROJECT1_SUBBAND_COEFF_H_\n")
        f.write("#define _PROJECT1_SUBBAND_COEFF_H_\n\n")
        f.write("#define PROJECT1_SUBBAND_D %d\n" % design["d"])
        f.write("#define PROJECT1_SUBBAND_ORDER %d\n\n" % design["order"])
        f.write("static const double g_project1_proto_h[PROJECT1_SUBBAND_ORDER] = {\n")
        for i, value in enumerate(h):
            f.write("    %.17e" % value)
            if i != len(h) - 1:
                f.write(",")
            if (i + 1) % 4 == 0:
                f.write("\n")
            else:
                f.write(" ")
        f.write("\n};\n\n")
        f.write("#endif\n")


def write_frequency_csv(path, omega, mag_db, group_delay):
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["omega_rad", "normalized_frequency_pi", "magnitude_db", "group_delay_samples"])
        for w, m, gd in zip(omega, mag_db, group_delay):
            writer.writerow([w, w / PI, m, gd])


def write_signal_csv(path, x, y, limit=2048):
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["n", "input", "output"])
        for i in range(min(limit, len(x), len(y))):
            writer.writerow([i, x[i], y[i]])


def main():
    parser = argparse.ArgumentParser(description="Project 1 subband auxiliary design and validation.")
    parser.add_argument("--out", default="outputs/project1_subband_aux", help="Output directory.")
    parser.add_argument("--d", type=int, default=8, help="Number of subbands.")
    args = parser.parse_args()

    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)

    design = design_prototype_filter(d=args.d)
    omega, mag_db, group_delay = frequency_response(design["h"])
    validation = run_analysis_synthesis_test(design["h"], d=args.d)

    write_coeff_header(out_dir / "project1_subband_coeff.h", design)
    write_frequency_csv(out_dir / "prototype_frequency_response.csv", omega, mag_db, group_delay)
    write_signal_csv(out_dir / "analysis_synthesis_signal_preview.csv",
                     validation["test_input"], validation["test_output"])

    report = out_dir / "project1_subband_aux_report.md"
    with report.open("w", encoding="utf-8") as f:
        f.write("# Project 1 Subband Auxiliary Design Report\n\n")
        f.write("## Design Target\n\n")
        f.write("- Application: audio/voice subband transmission and reconstruction.\n")
        f.write("- Subbands D: `%d`\n" % design["d"])
        f.write("- Pass edge: `(15/16) * pi / D = %.12f rad`\n" % design["omega_pass"])
        f.write("- Stop edge: `pi / D = %.12f rad`\n" % design["omega_stop"])
        f.write("- Pass ripple target: `< 0.4 dB`\n")
        f.write("- Stop attenuation target: `> 60 dB`\n\n")
        f.write("## Search Result\n\n")
        f.write("- q: `%d`\n" % design["q"])
        f.write("- FIR order/length N: `%d`\n" % design["order"])
        f.write("- Selected cutoff: `%.12f rad`\n" % design["cutoff"])
        f.write("- Pass-edge magnitude: `%.3f dB`\n" % design["pass_db"])
        f.write("- Stop-edge magnitude: `%.3f dB`\n\n" % design["stop_db"])
        f.write("## Offline Analysis/Synthesis Check\n\n")
        f.write("- Estimated integer delay: `%d samples`\n" % validation["delay_samples"])
        f.write("- Raw reconstruction SNR after delay alignment: `%.3f dB`\n" % validation["raw_snr_db"])
        f.write("- Best scalar gain correction: `%.6f`\n" % validation["gain_correction"])
        f.write("- Gain-corrected reconstruction SNR: `%.3f dB`\n" % validation["gain_corrected_snr_db"])
        f.write("- MSE after delay alignment: `%.6e`\n" % validation["mse"])
        f.write("- Max absolute error: `%.6e`\n" % validation["max_abs_error"])
        f.write("- 1 kHz reference THD estimate: `%.3f dB`\n\n" % validation["thd_db_1khz_reference"])
        f.write("## Generated Files\n\n")
        f.write("- `project1_subband_coeff.h`: prototype FIR coefficients for product-code migration.\n")
        f.write("- `prototype_frequency_response.csv`: frequency response and group delay data.\n")
        f.write("- `analysis_synthesis_signal_preview.csv`: first samples of offline input/output.\n\n")
        f.write("## Engineering Note\n\n")
        f.write("This auxiliary program is not product code. It is used to determine and justify filter parameters. ")
        f.write("Only the final coefficients and simplified real-time processing flow should be migrated into `Code/User`.\n")

    print("Project 1 auxiliary design complete.")
    print("Report:", report)
    print("Order:", design["order"], "q:", design["q"])
    print("Pass dB:", "%.3f" % design["pass_db"], "Stop dB:", "%.3f" % design["stop_db"])
    print("Raw SNR dB:", "%.3f" % validation["raw_snr_db"], "Delay:", validation["delay_samples"])
    print("Gain-corrected SNR dB:", "%.3f" % validation["gain_corrected_snr_db"])


if __name__ == "__main__":
    main()
