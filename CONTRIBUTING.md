# Contributing to Morph

The first step is deciding where the change belongs. Keep the user's workflow and the implementation under review easy to identify.

| Change | Repository and scope |
| --- | --- |
| Morph scene handling, gestures, display or memory | Develop here. State whether the change applies to the [standalone controller](integration/sdk-2/README.md) or to the [R31 integration](sdk2/morphcapture). |
| Independent player or extension | Use the [Hocket](https://github.com/erhenius/OP-XY-HOCKET), [Print Player](https://github.com/erhenius/OP-XY-Print-Player) or [Mic Trigger](https://github.com/erhenius/OP-XY-Mic-Trigger) repository. Test the tool independently. |
| Reusable platform capability | Start a focused SDK change from upstream `staging` and target `staging`. Include a minimal use case and tests for the service. |
| Catalog listing | Open a separate catalog-only PR against `main` for released features or `staging` for unreleased SDK support. Follow the [submission rules](https://github.com/etcetc000/open-xy/blob/staging/docs/catalog.md#submit-a-machine). |

## Catalog path for RC3

Reserve `morphcapture` as one AUX controller. The standalone player and extension reservations remain independent. [#637](https://github.com/etcetc000/open-xy/pull/637) covers the built-in controller display on M1–M3. [#928](https://github.com/etcetc000/open-xy/issues/928) tracks the full performance workflow and its outstanding SDK services. Use a separate machine entry once the unmodified SDK supports that workflow and the required measurements are available.

## What R31 establishes

R31 is a local reference implementation. The controller owns the instrument HUD and integrates the pad, MIDI, note delivery, capture and mic input. Its local platform extensions cannot enter an Open-XY catalog build under the [SDK 2 rules](https://github.com/etcetc000/open-xy/blob/staging/docs/catalog.md). A shared dependency would also need a supported integration path.

For the catalog, test each proposed source against an unmodified supported SDK. Preserve existing IDs, parameter slots and saved projects. Do not submit the R31 SDK patch, setup tools or example layout in an entry PR. Keep the existing 1.46 documentation and bundles tied to their sources.

### Independent checks before a submission

- **Morph** · Verify the controller, instrument display and input ownership, A/B persistence, return to S and parameter editing without the local providers. Exercise pad and MIDI behavior explicitly.
- **Hocket** · Verify player UI, routed note ownership and release, mute, project recall and per-voice Spray gain. Its reserved player ID is `hocket`. The R31 M4 HUD is part of Morph.
- **Print Player** · Verify live capture, audition, undo, pattern copies and protection against routing printed notes twice. Keep the reserved extension ID `print_player`.
- **Mic Triggers** · Verify independent mic input, menu ownership, Hold, Hit and Follow routing with AUX 5 monitoring off. Check the ID and extension requirements on the target branch.

## Keep the review focused

1. Start a fresh topic branch at the intended base. Check existing SDK proposals, including [#547](https://github.com/etcetc000/open-xy/pull/547) and [#637](https://github.com/etcetc000/open-xy/pull/637), for overlapping work before opening another.
2. Run the relevant host and target checks. Record the SDK revision and the exact source commit tested. State hardware checks separately and list anything still untested.
3. For a machine listing, tag the exact measured revision. Supply the catalog's required CPU evidence for that revision. Include timing evidence for extensions on the audio path. Review the [submission instructions on main](https://github.com/etcetc000/open-xy/blob/main/docs/catalog.md#submit-a-machine) and the [SDK 2 migration guidance](https://github.com/etcetc000/open-xy/blob/staging/docs/migration/v1-to-v2.md) at submission time.
4. Review the complete diff against the target. Each catalog change should cover one entry. Keep SDK, machine implementation and catalog reviews separate.

For the current R31 tests see [build instructions](docs/INSTALLATION.md) and [validation](docs/VALIDATION.md). Keep firmware images, personal layouts, logs, transfer packages and project data out of Git.
