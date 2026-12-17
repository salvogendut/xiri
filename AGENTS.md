# Fork workflow

Use `xiri` as the integration branch for both the IRIS and NetBSD forks.
IRIS is checked out at `../iris`; the NetBSD checkout is `../NetBSD-xiri`
and its origin is `salvogendut/NetBSD-xiri`. The older `../NetBSD-nixbench`
path remains a compatibility symlink.

All changes to Xiri `main` and to either fork's `xiri` branch go through pull
requests. Fetch the target branch from `origin` and start a `topic/<name>`
branch from that revision. Commit and test there. Push only the topic branch
and open a PR against the target branch in that repository. After the PR
merges, update the local target with a fast-forward and remove the completed
topic branch.

Check IRIS `upstream/main` at the start of each development cycle and once per
active day during longer cycles. Fetch from `https://github.com/techomancer/iris.git`,
review new commits, and merge them on a topic branch based on `origin/xiri`.
Preserve our fork changes when resolving conflicts, run the affected build
and regression checks, and submit the integration as a PR to the fork's `xiri`.
Record the checked upstream revision, integration result and validation in
the project documentation. These checks happen during active work, not through
an unattended background job.

Keep existing detached lab worktrees at their pinned commits for reproduction.
Do new development in the fork checkout or a topic worktree, and preserve
qualified artifacts until the replacement has been tested. See
[fork development](docs/FORKS.md) for the layout and reproduction instructions.

# Creating a Xiri system

Install the native XiriBSD ISO, boot the installed system, then run `xiriprep`
there as root with the target login. The owner can supply an installed IRIX
disk image (`--source`) or a fresh set of original IRIX CDs (`--cds`).
Qualify the two paths on separate blank disks. Existing prepared
CHDs and full desktop CDs are references for regression testing and recovery.
[Installation workflow and current coverage](docs/XIRI-INSTALLATION.md)

When IRIX behavior is uncertain, run the same application or probe on a
disposable copy of the matching original IRIX installation. Record the
observable result alongside the XiriBSD result.

Build the project's two reference IRIX installations from original media.
Also exercise `xiriprep` with an independently supplied installed IRIX disk.
Record the provenance, detected release and first desktop login separately
from the original-media tests.

# Release lines

Name every new XiriBSD installer ISO `xiribsd-OO.RR.rr-vv-YYYY-MM-DD.iso`.
Use the numeric NetBSD major, minor and patch release from the build sources,
the two-digit XiriBSD installer revision, and the build date. Use the
[workstation builder](docs/XIRI-INSTALLATION.md#build-the-native-indy-iso) to generate the name.

Always maintain both IRIX 6.5.22 and IRIX 6.5.30 versions. Keep their donor
images, import profiles, qualification records and test CHDs separate. Shared
native components require validation with both vendor releases. Never replace
the last qualified artifact for either release with an untested candidate.
