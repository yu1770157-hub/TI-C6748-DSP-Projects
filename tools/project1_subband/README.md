# Project 1 Subband Auxiliary Tools

This folder contains研发阶段辅助程序, not final DSP product code.

## Purpose

- Search prototype FIR low-pass filter parameters.
- Generate filter coefficients for later migration into product code.
- Produce frequency-response and group-delay data.
- Run an offline analysis/synthesis reconstruction check.

## Run

```powershell
python tools/project1_subband/design_validate.py --out outputs/project1_subband_aux
```

Generated files:

- `outputs/project1_subband_aux/project1_subband_aux_report.md`
- `outputs/project1_subband_aux/project1_subband_coeff.h`
- `outputs/project1_subband_aux/prototype_frequency_response.csv`
- `outputs/project1_subband_aux/analysis_synthesis_signal_preview.csv`

## Product-Code Rule

Do not move this whole script into `Code/User`. Only migrate final verified coefficients and the simplified real-time processing algorithm.
