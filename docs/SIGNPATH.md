# SignPath application draft

This draft records the details for the [SignPath Foundation application](https://signpath.org/apply). It is ready for the repository owner to review. TigrZip is awaiting application submission and approval.

## Application details

| Field | Proposed answer |
|---|---|
| Project | TigrZip |
| Repository and home page | [conkiubebong/TigrZip](https://github.com/conkiubebong/TigrZip) |
| Project description | TigrZip is a native archive manager with a Windows GUI and CLI. It creates, reads and extracts archives and supports password protection, volume splitting and archive editing for ZIP and 7z. |
| License | TigrZip source is dual-licensed under MIT and Apache-2.0. Dependency terms are listed in [THIRD_PARTY_NOTICES](../THIRD_PARTY_NOTICES). |
| Public Windows distribution | [GitHub Release v0.3.0](https://github.com/conkiubebong/TigrZip/releases/tag/v0.3.0) contains a per-user Setup EXE and portable ZIP. The installer creates a Start menu shortcut and a Windows uninstall entry. |
| Requested signing scope | Authenticode signing and timestamping for the project's own Windows x64 NSIS installer. The initial artifact is `TigrZip-v0.3.0-windows-x64-Setup.exe`. |
| Build system | [GitHub-hosted Actions](../.github/workflows/windows-setup.yml), with an Ubuntu runner for native libraries and a Windows runner for the Tigr binaries, installer and install lifecycle tests. Both jobs build from the run's repository checkout. |
| Contact | The [repository owner](https://github.com/conkiubebong) should supply the contact email used for SignPath enrollment. |

The initial signed installer will be rebuilt in CI from the v0.3.0 application source. The workflow uses checksummed tool and dependency packages and compiles the Tigr CLI, DaoMaiUI GUI, native bridge, libarchive and 7-Zip library. The bundled 7-Zip build uses `DISABLE_RAR=1` to exclude its unRAR-restricted codec sources. TigrZip continues to read RAR through libarchive. The official 7-Zip CLI is used as a test reference outside the installer payload. [7-Zip source and license](https://github.com/ip7z/7zip/tree/26.06/DOC)

The first hosted build passed the archive and UTF-8 path tests, the GUI click tests, and the per-user install, launch, reinstall and uninstall tests. The installer was unsigned at this stage. [GitHub Actions build and test logs](https://github.com/conkiubebong/TigrZip/actions/runs/49837790295)

The intended publisher certificate is **SignPath Foundation**. Before submission, the repository owner should confirm the maintainer as author, reviewer and release approver, or name the team members who will fill those roles. Confirm that they use MFA on GitHub and SignPath. TigrZip's archive operations are local and have no telemetry. Setup writes the selected application directory, the current user's Start menu shortcut and the current user's uninstall registration. [SignPath Foundation terms](https://signpath.org/terms)

## Configure the approved project

1. Link the approved SignPath project to this repository and configure GitHub.com as its trusted build system. Install the SignPath GitHub App with access to TigrZip for audit log evaluation. [SignPath GitHub setup](https://docs.signpath.io/trusted-build-systems/github)
2. Add [the installer artifact configuration](../.signpath/windows-setup.xml) as `windows-setup`. It restricts signing to the v0.3.0 Setup name and TigrZip version metadata. Use an Authenticode release policy with origin verification and manual approval. [Artifact configuration reference](https://docs.signpath.io/artifact-configuration/reference)
3. Configure GitHub Actions variables `SIGNPATH_ORGANIZATION_ID`, `SIGNPATH_PROJECT_SLUG` and `SIGNPATH_SIGNING_POLICY_SLUG`. Add `SIGNPATH_API_TOKEN` as a repository secret with submitter access limited to the release policy.
4. Add the SignPath attribution to the project's code signing policy once the Foundation authorizes it. The wording and required team information are listed in the [Foundation terms](https://signpath.org/terms#conditions-for-the-website--repository).
5. Run **Windows x64 Setup** on `main` with `sign_release` enabled and approve the request in SignPath. The signed installer must pass Windows trust verification, SignTool verification with a timestamp, and the installer lifecycle tests. Then the workflow replaces the two Setup assets on v0.3.0 and checks their public downloads against SHA-256.

The default workflow run produces an unsigned installer as an Actions artifact for review.
