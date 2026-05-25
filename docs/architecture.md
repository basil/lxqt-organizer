# Storage and Service Layer Rules

Keep vdir filesystem rules below the repository line. `Vdir` owns filesystem
validation, atomic writes, content-hash etags, and metadata IO.
`VdirItemRepository` is the StorageRef contract above it.

Serialize vdir disk IO by canonical filesystem path. `VdirIoScheduler` is owned
by `OrganizerApplicationContext`, keyed by canonical vdir path, and shared by all
windows, appointment/task/contact services, imports, metadata writes, and
disk-backed reads. The scheduler is generic: it accepts labelled callables by
path and provides ordering/threading only. Storage semantics stay in services and
repositories. `VdirItemRepository` is the boundary that submits synchronous vdir
operations to the scheduler when one is configured. Async service entry points
submit the whole storage operation directly to the scheduler using the touched
vdir path, or the lowest canonical path when an operation may touch two vdirs,
so leaf repository calls run inline for that path and opposite-direction moves
do not deadlock.

The scheduler exposes `QFuture`/`QPromise`-backed asynchronous submission plus a
blocking helper for synchronous repository methods. It uses one Qt event-loop
worker thread per vdir path initially, with one FIFO queue for reads and writes.
Do not let reads bypass queued writes for the same vdir. Standalone/CLI services
may be constructed without a scheduler and then use direct synchronous IO.

Do not add advisory `.lock` files back to vdir item or metadata writes.
Correctness comes from per-process FIFO ordering, atomic no-clobber
creates/replacements, and etag preconditions. External tools such as vdirsyncer,
khal, and khard do not participate in an Organizer lock protocol, so stale
external changes must surface as conflicts rather than being hidden by local
locks.

Keep serialization at the codec boundary. Only `ICalendar`, `VCard`, and the
item repositories should call KF6 serialization APIs directly.

Keep calendar utility responsibilities separated. Recurrence conversion remains
behind the `CalendarUtils` recurrence APIs, event patching lives in
`EventPatcher`, alarm persistence lives in `alarmencoding.cpp`, and custom
incidence fields/attachment helpers live in `incidencefields.cpp`.

Services own user operations. `AppointmentService`, `TaskService`, and
`ContactService` validate collection capabilities, perform writes, and translate
repository failures into `StorageStatus` results.

Successful add, update, save, and move results return snapshots with the
committed `StorageRef`. In particular, `snapshot.storage.etag` is the new etag
from storage, not the caller's input precondition etag.

Readers own read-side projection. `AppointmentReader` expands occurrences and
returns snapshots for UI use. UI code should use snapshots and editor data
instead of inspecting `KCalendarCore` objects.

Snapshots are immutable views by convention, not by global enforcement.
`CalendarSnapshot::*Ptr` members are ref-counted handles to const KF6 objects,
but another live mutable KF6 pointer may still alias the same object. Callers
that need mutation must clone first and send the edited value through a service.
`CalendarObject` uses a single optional discriminated payload so a stored item
has at most one calendar payload shape. `ContactSnapshot::addressee()` remains
the contact payload accessor, while UI-facing tables and reports must use
`ContactDisplaySnapshot` or `ContactEditorData` instead of inspecting preferred
address/phone objects.

`MainWindow` receives application services from `OrganizerApplicationContext`.
Do not add by-value service ownership back to `MainWindow`; service lifetime
belongs to the application context so references stay stable across windows and
catalog reloads.

Cross-collection moves are best-effort. The destination item is created first;
if source removal fails, the destination copy is removed. A failed cleanup is
reported as `MoveStatus::RollbackFailed` and must be logged.

Cross-vdir moves are orchestrated by services as destination create, source
remove, and optional destination rollback. Because repositories serialize each
file operation at the vdir boundary, the two vdirs do not need a compound lock.
Do not try to acquire two vdir queues as a compound lock. Same-vdir moves remain
single update jobs, not create-then-delete operations.

Move and save results are discriminated outcomes. Same-collection edits return
an update outcome; cross-collection moves return a move outcome with destination
creation, source removal, and rollback state. Do not synthesize create/remove
statuses for an operation that only updated an existing item.

Service and storage caches are thread-safe and long-lived per service/repository
instance. `VdirItemRepository` owns a `Vdir` so each cached repository keeps its
vdir etag cache. `Vdir`, `CalendarItemStore`, `ContactService`'s generic item
store, and `AppointmentReader` guard mutable caches with mutexes. Catalog reloads
must go through `OrganizerApplicationContext::reloadCollections()` or
`loadCollections()`, which invalidates service and reader caches after a
successful reload.

`VdirChangeMonitor` owns filesystem watcher handling. It watches canonical vdir
directories, debounces directory-change events, and reports changed paths to
`OrganizerApplicationContext`. The application context maps changed paths back
to current calendar/address-book collection IDs and invalidates only those
service repositories plus affected appointment occurrence cache entries. Unknown
watcher paths fall back to a full cache clear for correctness. Windows also
listen to the shared monitor to refresh visible calendar/contact views; they
must not add separate vdir filesystem watchers. Watcher events do not cancel
queued writes.

Keep vdir etags content-hash based. `Vdir` may cache hashes by href, size, and
mtime to avoid repeated digest work, but local creates, updates, and deletes must
clear stale item-state data before returning. External changes are handled by
path-scoped repository invalidation from `VdirChangeMonitor`; do not make
correctness depend on directory timestamp precision alone.

Cache mutexes are leaf locks. `Vdir::m_etagCacheMutex`,
`Vdir::m_itemStatesCacheMutex`, `ItemStore::m_repositoriesMutex`, and
`AppointmentReader::m_occurrenceCacheMutex` must not be held while taking another
cache mutex or while calling a user-supplied callback. Const reads and writes are
reentrant; repositories are cached as `std::shared_ptr` so a worker may keep a
repository alive across a catalog reload intentionally.
