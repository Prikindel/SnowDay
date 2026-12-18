# Code signing policy

**The Windows executables for SnowDay 1.2.0, SnowDay Personal 1.2.0 and SnowDay Snow 1.1.0 are unsigned.** The project does not currently have a signing certificate from the SignPath Foundation. Check the [release notes](https://github.com/Prikindel/SnowDay/releases) for the status of each download.

## Who reviews releases

[Prikindel](https://github.com/Prikindel) maintains SnowDay and is the project's committer, code reviewer and release approver. The maintainer reviews external contributions before merging them and must approve each individual signing request. Everyone with repository or signing access must use multi-factor authentication on GitHub and SignPath.

## What may be signed

Only the SnowDay project’s own Windows executable, built from reviewed source in [Prikindel/SnowDay](https://github.com/Prikindel/SnowDay), is eligible. The landscape, icon and recorded spoken lines are data files tracked in the repository. The [build instructions](https://github.com/Prikindel/SnowDay/blob/main/README.md#сборка) describe how to regenerate them. No downloaded executables, user-supplied music or third-party tools are submitted for signing.

1. Build on a GitHub-hosted Windows runner from the reviewed release tag. Match the binary's product name, original filename and version to SnowDay, SnowDay.exe and the tag.
2. Run the tests and upload only the unsigned executable as a GitHub Actions artifact. Record the commit, run, artifact and SHA-256 digest.
3. If SignPath access is approved and configured, submit that artifact through the trusted GitHub integration. The approver checks the source, workflow and build results before manually approving the request.
4. Verify the returned Authenticode signature and timestamp before publishing. Create the portable archive from that same executable, then calculate checksums for both downloads.

## SignPath attribution for future signed releases

The following attribution applies only to releases explicitly marked as signed under this program.

Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).

## Checking a download

Download the executable and SHA256SUMS.txt from the same release. Compare the output of `Get-FileHash .\SnowDay.exe -Algorithm SHA256` with the entry for SnowDay.exe. A matching checksum confirms that the files match. For a signed release, also check the Digital Signatures tab in file properties or use `Get-AuthenticodeSignature .\SnowDay.exe`. The current release should report `NotSigned`.

See the [privacy policy](PRIVACY.md) for what SnowDay stores on the device.
