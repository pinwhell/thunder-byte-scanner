//! Rust bindings for Thunder Byte Scanner (TBS).
//!
//! Provides both raw C FFI declarations in [`sys`] and safe, lifetime-checked
//! wrappers ([`Scanner`], [`Target`], [`Pattern`], and [`Match`]).

use std::any::Any;
use std::ffi::{c_void, CStr, CString};
use std::fmt;
use std::marker::PhantomData;
use std::panic::{catch_unwind, resume_unwind, AssertUnwindSafe};
use std::ptr::NonNull;

/// Raw C FFI bindings matching `include/thunder_byte_scanner.h`.
#[allow(non_camel_case_types)]
pub mod sys {
    use std::ffi::{c_char, c_int, c_void};

    #[repr(C)]
    pub struct tbs_scanner_t {
        _private: [u8; 0],
    }

    #[repr(C)]
    pub struct tbs_target_t {
        _private: [u8; 0],
    }

    #[repr(C)]
    #[derive(Debug, Copy, Clone, PartialEq, Eq)]
    pub enum tbs_status_t {
        tbs_status_success = 0,
        tbs_status_invalid_argument = 1,
        tbs_status_invalid_pattern = 2,
        tbs_status_out_of_memory = 3,
        tbs_status_unsupported_backend = 4,
        tbs_status_internal_error = 5,
    }

    #[repr(C)]
    #[derive(Debug, Copy, Clone, PartialEq, Eq)]
    pub enum tbs_backend_t {
        tbs_backend_auto = 0,
        tbs_backend_scalar = 1,
        tbs_backend_sse42 = 2,
        tbs_backend_avx2 = 3,
        tbs_backend_avx512 = 4,
    }

    #[repr(C)]
    #[derive(Debug, Copy, Clone, PartialEq, Eq)]
    pub enum tbs_action_t {
        tbs_continue = 0,
        tbs_stop = 1,
    }

    #[repr(C)]
    #[derive(Debug, Copy, Clone)]
    pub struct tbs_region_t {
        pub data: *const c_void,
        pub size: usize,
    }

    #[repr(C)]
    #[derive(Debug, Copy, Clone)]
    pub struct tbs_pattern_t {
        pub signature: *const c_char,
        pub regions: *const tbs_region_t,
        pub region_count: usize,
        pub user_data: *const c_void,
    }

    #[repr(C)]
    #[derive(Debug, Copy, Clone)]
    pub struct tbs_match_t {
        pub pattern_id: u32,
        pub region_id: u32,
        pub offset: usize,
        pub user_data: *const c_void,
    }

    pub type tbs_callback_t = Option<
        unsafe extern "C" fn(
            matches: *const tbs_match_t,
            match_count: usize,
            user_data: *mut c_void,
        ) -> tbs_action_t,
    >;

    extern "C" {
        pub fn tbs_create(backend: tbs_backend_t) -> *mut tbs_scanner_t;
        pub fn tbs_destroy(scanner: *mut tbs_scanner_t);

        pub fn tbs_target_create(
            scanner: *mut tbs_scanner_t,
            patterns: *const tbs_pattern_t,
            pattern_count: usize,
            out_target: *mut *mut tbs_target_t,
        ) -> tbs_status_t;

        pub fn tbs_target_destroy(target: *mut tbs_target_t);

        pub fn tbs_target_scan(
            target: *mut tbs_target_t,
            callback: tbs_callback_t,
            user_data: *mut c_void,
        ) -> tbs_status_t;

        pub fn tbs_status_string(status: tbs_status_t) -> *const c_char;
        pub fn tbs_scanner_backend(scanner: *const tbs_scanner_t) -> tbs_backend_t;
        pub fn tbs_backend_string(backend: tbs_backend_t) -> *const c_char;
        pub fn tbs_backend_is_supported(backend: tbs_backend_t) -> c_int;
    }
}

/// Error / status codes returned by TBS operations.
#[derive(Debug, Copy, Clone, PartialEq, Eq, Hash)]
pub enum Status {
    InvalidArgument,
    InvalidPattern,
    OutOfMemory,
    UnsupportedBackend,
    InternalError,
}

impl Status {
    fn from_raw(raw: sys::tbs_status_t) -> Result<(), Self> {
        match raw {
            sys::tbs_status_t::tbs_status_success => Ok(()),
            sys::tbs_status_t::tbs_status_invalid_argument => Err(Self::InvalidArgument),
            sys::tbs_status_t::tbs_status_invalid_pattern => Err(Self::InvalidPattern),
            sys::tbs_status_t::tbs_status_out_of_memory => Err(Self::OutOfMemory),
            sys::tbs_status_t::tbs_status_unsupported_backend => Err(Self::UnsupportedBackend),
            sys::tbs_status_t::tbs_status_internal_error => Err(Self::InternalError),
        }
    }

    fn to_raw(self) -> sys::tbs_status_t {
        match self {
            Self::InvalidArgument => sys::tbs_status_t::tbs_status_invalid_argument,
            Self::InvalidPattern => sys::tbs_status_t::tbs_status_invalid_pattern,
            Self::OutOfMemory => sys::tbs_status_t::tbs_status_out_of_memory,
            Self::UnsupportedBackend => sys::tbs_status_t::tbs_status_unsupported_backend,
            Self::InternalError => sys::tbs_status_t::tbs_status_internal_error,
        }
    }
}

impl fmt::Display for Status {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let ptr = unsafe { sys::tbs_status_string(self.to_raw()) };
        let msg = unsafe { CStr::from_ptr(ptr) }.to_string_lossy();
        f.write_str(&msg)
    }
}

impl std::error::Error for Status {}

/// Execution backend selection.
#[derive(Debug, Copy, Clone, PartialEq, Eq, Hash)]
pub enum Backend {
    Auto,
    Scalar,
    Sse42,
    Avx2,
    Avx512,
}

impl Backend {
    fn to_raw(self) -> sys::tbs_backend_t {
        match self {
            Self::Auto => sys::tbs_backend_t::tbs_backend_auto,
            Self::Scalar => sys::tbs_backend_t::tbs_backend_scalar,
            Self::Sse42 => sys::tbs_backend_t::tbs_backend_sse42,
            Self::Avx2 => sys::tbs_backend_t::tbs_backend_avx2,
            Self::Avx512 => sys::tbs_backend_t::tbs_backend_avx512,
        }
    }

    fn from_raw(raw: sys::tbs_backend_t) -> Self {
        match raw {
            sys::tbs_backend_t::tbs_backend_auto => Self::Auto,
            sys::tbs_backend_t::tbs_backend_scalar => Self::Scalar,
            sys::tbs_backend_t::tbs_backend_sse42 => Self::Sse42,
            sys::tbs_backend_t::tbs_backend_avx2 => Self::Avx2,
            sys::tbs_backend_t::tbs_backend_avx512 => Self::Avx512,
        }
    }

    /// Returns `true` if this backend is supported on the current CPU and OS.
    pub fn is_supported(self) -> bool {
        unsafe { sys::tbs_backend_is_supported(self.to_raw()) != 0 }
    }
}

impl fmt::Display for Backend {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let ptr = unsafe { sys::tbs_backend_string(self.to_raw()) };
        let msg = unsafe { CStr::from_ptr(ptr) }.to_string_lossy();
        f.write_str(&msg)
    }
}

/// Callback flow control action.
#[derive(Debug, Copy, Clone, PartialEq, Eq, Hash)]
pub enum Action {
    Continue,
    Stop,
}

impl Action {
    fn to_raw(self) -> sys::tbs_action_t {
        match self {
            Self::Continue => sys::tbs_action_t::tbs_continue,
            Self::Stop => sys::tbs_action_t::tbs_stop,
        }
    }
}

/// A pattern definition referencing regions `&'r [u8]` and optional metadata `&'r U`.
#[derive(Debug)]
pub struct Pattern<'p, 'r, U = ()> {
    pub signature: &'p str,
    pub regions: &'p [&'r [u8]],
    pub user_data: Option<&'r U>,
}

impl<'p, 'r, U> Copy for Pattern<'p, 'r, U> {}

impl<'p, 'r, U> Clone for Pattern<'p, 'r, U> {
    fn clone(&self) -> Self {
        *self
    }
}

impl<'p, 'r> Pattern<'p, 'r, ()> {
    /// Creates a pattern without user metadata.
    pub fn new(signature: &'p str, regions: &'p [&'r [u8]]) -> Self {
        Self {
            signature,
            regions,
            user_data: None,
        }
    }
}

impl<'p, 'r, U> Pattern<'p, 'r, U> {
    /// Creates a pattern with borrowed user metadata attached to every match.
    pub fn with_user_data(
        signature: &'p str,
        regions: &'p [&'r [u8]],
        user_data: &'r U,
    ) -> Self {
        Self {
            signature,
            regions,
            user_data: Some(user_data),
        }
    }
}

/// A verified match reported by [`Target::scan`] or [`Target::scan_each`].
#[repr(transparent)]
pub struct Match<'a, U = ()> {
    raw: sys::tbs_match_t,
    _marker: PhantomData<&'a U>,
}

impl<'a, U> Copy for Match<'a, U> {}

impl<'a, U> Clone for Match<'a, U> {
    fn clone(&self) -> Self {
        *self
    }
}

impl<'a, U> Match<'a, U> {
    /// Index of the matching pattern in the array passed to [`Scanner::compile`].
    pub fn pattern_id(&self) -> u32 {
        self.raw.pattern_id
    }

    /// Index of the matching region in that pattern's region slice.
    pub fn region_id(&self) -> u32 {
        self.raw.region_id
    }

    /// Byte offset of the match relative to the start of the region.
    pub fn offset(&self) -> usize {
        self.raw.offset
    }

    /// Borrowed user metadata associated with the matching pattern, if any.
    pub fn user_data(&self) -> Option<&'a U> {
        let ptr = self.raw.user_data as *const U;
        unsafe { ptr.as_ref() }
    }
}

impl<'a, U> fmt::Debug for Match<'a, U> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Match")
            .field("pattern_id", &self.pattern_id())
            .field("region_id", &self.region_id())
            .field("offset", &self.offset())
            .field("has_user_data", &(!self.raw.user_data.is_null()))
            .finish()
    }
}

/// Scanning environment encapsulating CPU detection and backend dispatch.
pub struct Scanner {
    ptr: NonNull<sys::tbs_scanner_t>,
}

unsafe impl Send for Scanner {}
unsafe impl Sync for Scanner {}

impl Scanner {
    /// Creates a scanner using the requested backend.
    pub fn new(backend: Backend) -> Result<Self, Status> {
        let ptr = unsafe { sys::tbs_create(backend.to_raw()) };
        match NonNull::new(ptr) {
            Some(nn) => Ok(Self { ptr: nn }),
            None => {
                if !backend.is_supported() {
                    Err(Status::UnsupportedBackend)
                } else {
                    Err(Status::OutOfMemory)
                }
            }
        }
    }

    /// Returns the actual execution backend selected for this scanner.
    pub fn backend(&self) -> Backend {
        Backend::from_raw(unsafe { sys::tbs_scanner_backend(self.ptr.as_ptr()) })
    }

    /// Compiles `patterns` into a reusable [`Target`] bound to this scanner and
    /// the lifetimes of the borrowed region slices and pattern metadata.
    pub fn compile<'r, 'p, U>(
        &'r self,
        patterns: &[Pattern<'p, 'r, U>],
    ) -> Result<Target<'r, U>, Status> {
        if patterns.is_empty() {
            return Err(Status::InvalidArgument);
        }

        let mut c_sigs = Vec::with_capacity(patterns.len());
        let mut region_storage: Vec<Vec<sys::tbs_region_t>> = Vec::with_capacity(patterns.len());

        for pat in patterns {
            if pat.regions.is_empty() {
                return Err(Status::InvalidArgument);
            }
            let c_sig = CString::new(pat.signature).map_err(|_| Status::InvalidPattern)?;
            c_sigs.push(c_sig);

            let mut regs = Vec::with_capacity(pat.regions.len());
            for &slice in pat.regions {
                let data_ptr = if slice.is_empty() {
                    std::ptr::null()
                } else {
                    slice.as_ptr() as *const c_void
                };
                regs.push(sys::tbs_region_t {
                    data: data_ptr,
                    size: slice.len(),
                });
            }
            region_storage.push(regs);
        }

        let mut c_patterns = Vec::with_capacity(patterns.len());
        for (i, pat) in patterns.iter().enumerate() {
            let ud = match pat.user_data {
                Some(r) => (r as *const U) as *const c_void,
                None => std::ptr::null(),
            };
            c_patterns.push(sys::tbs_pattern_t {
                signature: c_sigs[i].as_ptr(),
                regions: region_storage[i].as_ptr(),
                region_count: region_storage[i].len(),
                user_data: ud,
            });
        }

        let mut raw_target: *mut sys::tbs_target_t = std::ptr::null_mut();
        let st = unsafe {
            sys::tbs_target_create(
                self.ptr.as_ptr(),
                c_patterns.as_ptr(),
                c_patterns.len(),
                &mut raw_target,
            )
        };
        Status::from_raw(st)?;

        let nn = NonNull::new(raw_target).ok_or(Status::InternalError)?;
        Ok(Target {
            ptr: nn,
            _marker: PhantomData,
        })
    }

    /// Returns the underlying raw C pointer.
    pub fn as_raw(&self) -> *mut sys::tbs_scanner_t {
        self.ptr.as_ptr()
    }
}

impl Drop for Scanner {
    fn drop(&mut self) {
        unsafe {
            sys::tbs_destroy(self.ptr.as_ptr());
        }
    }
}

/// A compiled, reusable scanning target borrowing region buffers and metadata for `'a`.
pub struct Target<'a, U = ()> {
    ptr: NonNull<sys::tbs_target_t>,
    _marker: PhantomData<(&'a Scanner, &'a [u8], &'a U)>,
}

unsafe impl<'a, U: Sync> Send for Target<'a, U> {}
unsafe impl<'a, U: Sync> Sync for Target<'a, U> {}

impl<'a, U> Target<'a, U> {
    /// Executes the scan, invoking `callback` with batches of verified [`Match`] items.
    pub fn scan<F>(&self, mut callback: F) -> Result<(), Status>
    where
        F: FnMut(&[Match<'a, U>]) -> Action,
    {
        struct State<F> {
            callback: F,
            panic_payload: Option<Box<dyn Any + Send>>,
        }

        unsafe extern "C" fn trampoline<'a, U: 'a, F>(
            matches: *const sys::tbs_match_t,
            match_count: usize,
            user_data: *mut c_void,
        ) -> sys::tbs_action_t
        where
            F: FnMut(&[Match<'a, U>]) -> Action,
        {
            let state = &mut *(user_data as *mut State<F>);
            let slice = if match_count == 0 || matches.is_null() {
                &[]
            } else {
                std::slice::from_raw_parts(matches as *const Match<'a, U>, match_count)
            };

            match catch_unwind(AssertUnwindSafe(|| (state.callback)(slice))) {
                Ok(action) => action.to_raw(),
                Err(payload) => {
                    state.panic_payload = Some(payload);
                    sys::tbs_action_t::tbs_stop
                }
            }
        }

        let mut state = State {
            callback: &mut callback,
            panic_payload: None,
        };

        let st = unsafe {
            sys::tbs_target_scan(
                self.ptr.as_ptr(),
                Some(trampoline::<'a, U, &mut F>),
                (&mut state as *mut State<&mut F>) as *mut c_void,
            )
        };

        if let Some(payload) = state.panic_payload {
            resume_unwind(payload);
        }

        Status::from_raw(st)
    }

    /// Executes the scan, invoking `callback` once per verified [`Match`].
    pub fn scan_each<F>(&self, mut callback: F) -> Result<(), Status>
    where
        F: FnMut(Match<'a, U>) -> Action,
    {
        self.scan(|batch| {
            for &m in batch {
                if callback(m) == Action::Stop {
                    return Action::Stop;
                }
            }
            Action::Continue
        })
    }

    /// Scans and collects all matches into a `Vec`.
    pub fn scan_all(&self) -> Result<Vec<Match<'a, U>>, Status> {
        let mut results = Vec::new();
        self.scan(|batch| {
            results.extend_from_slice(batch);
            Action::Continue
        })?;
        Ok(results)
    }

    /// Returns the underlying raw C pointer.
    pub fn as_raw(&self) -> *mut sys::tbs_target_t {
        self.ptr.as_ptr()
    }
}

impl<'a, U> Drop for Target<'a, U> {
    fn drop(&mut self) {
        unsafe {
            sys::tbs_target_destroy(self.ptr.as_ptr());
        }
    }
}
