# Account and settings

AccountSettings.cpp implements the local profile interface, portrait selection and decoding,
and expanded/collapsed sidebar portrait presentation. Profile data belongs to the offline workspace;
this interface does not establish a cloud account session.

Window declarations live in [Shell](../../Shell/README.md), and persisted workspace fields live in
[Workspace](../../Workspace/README.md).

Account & Settings also provides **Your Data > Export User Data** for the saved Windows workspace
and owned attachments. Export leaves visible unsaved profile drafts unchanged.
