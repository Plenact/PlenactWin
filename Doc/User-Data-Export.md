# Windows user-data export

Open Account & Settings from the profile icon and choose **Export User Data** under **Your Data**.
Choose a ZIP destination using the native Windows save dialog. Export captures the currently saved
workspace; unsaved profile/name/photo/settings drafts are not saved or included by this action.
Save those changes first if they should be included.

The archive contains:

- `workspace.json`: Complete current Windows-native workspace model, including Boards, Lists,
  active and archived Cards, Notes, metadata, checklists/progress/links, comments/history, templates,
  daily plans/priorities, Activity, profile name/encoded thumbnail, and saved preferences.
- `attachments/`: Every regular file in the current owned flat attachment store, including retained
  unreferenced originals and files referenced by archived or template Cards.
- `manifest.json`: Format identifier `Plenact.Windows.UserData.v1`, UTC snapshot time, and the
  byte count and ZIP CRC-32 of each payload entry; the manifest excludes itself.
- `README.txt`: Export-format and usage boundaries.

This is an ordinary, unencrypted ZIP with stored entries and UTF-8 names. CRC-32 checks accidental
corruption; it is not authentication or a cryptographic signature. ZIP entry timestamps are fixed
container metadata, not original filesystem creation/modification times. Original file bytes and
all current native model values are retained; filesystem permissions/streams are not part of this format.
The profile thumbnail is embedded in workspace.json; an external photo originally chosen from a
user folder is not an owned original and is not copied from that external location.

This Windows-local format is not the unpublished iOS export format or a canonical Model 1.0/1.1
workspace package. The new iOS exporter was unavailable for comparison. This feature adds export;
it does not add in-app import/restore, cloud upload, or cross-device synchronization. The ZIP can be
opened with a standard archive reader to inspect its contents.

## Completion and failure behavior

Archive I/O runs on a worker thread. The saved snapshot is independent of later draft edits.
Save and Export are disabled while the current export runs. Cancel closes settings and requests
cancellation; closing the application also requests cancellation. A complete archive is flushed and
atomically published only after all entries are written. Existing destinations are replaced only
through the explicitly chosen native save path; normal failure/cancellation preserves them.

Missing referenced originals, inaccessible/locked files, nested directories, reparse points, and
case-colliding attachment names cause failure rather than a reduced export. Originals are held open
without write/delete sharing while copied. The destination must be outside the application's local
data directory. ZIP32 limits are explicit: archives remain below 4 GiB with at most 65,534 entries.
Oversize exports fail without publishing truncated output.

Normal failures remove the operation's staging file. Forced process termination can leave a uniquely
named `.Plenact-user-data-*.tmp` beside the destination; it is not a completed export. Source data is
never removed, rewritten, or uploaded by export.

## Verification

The native regression runner covers saved-snapshot independence, active/archived/template originals,
Unicode names, retained orphan and empty files, cancellation cleanup, locked/missing originals,
unsupported directories, destination protection, and preservation of an existing ZIP on failure.
An explicit `PLENACT_EXPORT_TEST_OUTPUT` environment path retains a synthetic archive for independent
ZIP-reader verification. Normal tests use isolated temporary data and clean up only their own fixture.
