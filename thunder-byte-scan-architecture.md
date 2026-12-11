# Thunder Byte Scanner (TBS)
## System Architecture

### 1. Introduction

Thunder Byte Scanner (TBS) is a high-performance multi-pattern memory scanning engine.

It is designed to search for multiple binary signatures across multiple independent memory regions within a unified scanning environment.

TBS provides a structured way to define patterns, associate them with memory regions, organize scanning operations, and retrieve matching results.

Its architecture emphasizes three fundamental concepts:

- Pattern identity.
- Region association.
- Unified scanning execution.

The system is designed to remain simple from the user's perspective while allowing its internal execution capabilities to evolve independently.

---

### 2. Architectural Vision

TBS is built around a central idea:

**Multiple patterns, multiple regions, one scanning system.**

Rather than treating every signature as an isolated search operation, TBS organizes patterns into a unified target.

Each pattern maintains its own identity and its own relationship with the memory regions it searches.

The system coordinates these relationships and executes the requested scanning operation.

This creates a clear distinction between how users describe their scanning requirements and how TBS fulfills them.

---

### 3. Core Architecture

TBS is organized around four primary entities.

| Entity | Description |
|---|---|
| Scanner | The main scanning environment. |
| Target | A collection of patterns prepared for scanning. |
| Pattern | An individual binary signature associated with memory regions. |
| Region | An independent memory area searched by a pattern. |

Their relationship is represented below:

```text
                 THUNDER BYTE SCANNER
                           |
                           |
                        SCANNER
                           |
                           |
                         TARGET
                           |
             +-------------+-------------+
             |             |             |
          PATTERN 0     PATTERN 1     PATTERN 2
             |             |             |
          REGIONS       REGIONS       REGIONS
          +-----+       +-----+       +-----+
          |     |       |     |       |     |
         R0    R1      R0    R1      R0
```

The scanner provides the environment in which targets are created and executed.

The target represents the complete collection of patterns participating in a scanning operation.

Patterns maintain their individual identities and region associations.

Regions represent the independent memory areas in which patterns are searched.

---

### 4. Scanner

The Scanner is the central entry point into TBS.

It represents the scanning environment and provides access to the system's scanning capabilities.

Its responsibilities include:

- Establishing a scanning environment.
- Managing scanning configuration.
- Providing access to target creation.
- Coordinating scanning operations.
- Managing its own lifecycle.

A scanner can be used to create multiple targets.

The scanner does not represent a particular signature or memory region. It provides the environment in which those elements are organized and processed.

---

### 5. Target

A Target represents a complete collection of patterns prepared for scanning.

It is the central organizational unit of a scanning operation.

A target contains multiple patterns, each maintaining its own associated regions and metadata.

Conceptually:

```text
TARGET
  |
  +-- PATTERN 0
  |      |
  |      +-- REGION 0
  |      +-- REGION 1
  |
  +-- PATTERN 1
  |      |
  |      +-- REGION 0
  |      +-- REGION 1
  |      +-- REGION 2
  |
  +-- PATTERN 2
         |
         +-- REGION 0
```

A target is prepared once and can be reused across multiple scanning operations.

This separates the definition of scanning requirements from their execution.

---

### 6. Pattern

A Pattern represents an individual binary signature.

It is an independent entity within a target.

Each pattern has:

- A unique identity within its target.
- A binary signature.
- An associated collection of regions.
- Optional user-defined metadata.

Patterns remain logically independent even when they share the same memory regions.

For example:

```text
PATTERN A
    Signature: 48 8B ?? ?? 89 FF
    Regions:
        REGION 0
        REGION 1

PATTERN B
    Signature: 40 53 48 83 EC ?
    Regions:
        REGION 0
        REGION 1

PATTERN C
    Signature: 48 45 4C 4C 4F
    Regions:
        REGION 0
```

Each pattern defines what TBS searches for and where it searches.

TBS must preserve this relationship throughout the entire scanning lifecycle.

---

### 7. Region

A Region represents an independent memory search space.

It defines the memory area in which an associated pattern is evaluated.

A region has:

- A memory address.
- A memory size.
- An identity relative to its associated pattern.

Regions can be shared between multiple patterns.

Sharing a region does not merge the identities of those patterns.

Each region remains an independent search boundary.

**A match cannot span across two different regions.**

This guarantees that every match belongs to a specific pattern and a specific region.

---

### 8. Pattern-to-Region Relationship

The relationship between patterns and regions is one of the defining characteristics of TBS.

A pattern does not necessarily search every region in a target.

Instead, each pattern has its own region collection.

For example:

```text
TARGET
  |
  +-- PATTERN 0
  |      |
  |      +-- REGION A
  |      +-- REGION B
  |
  +-- PATTERN 1
  |      |
  |      +-- REGION A
  |      +-- REGION C
  |
  +-- PATTERN 2
         |
         +-- REGION B
```

This model provides flexibility.

Different signatures can search different memory areas without requiring separate scanners or targets.

It also allows multiple patterns to reference the same memory without duplicating the underlying memory buffers.

---

### 9. Target Preparation

Before scanning begins, TBS prepares the target.

This phase establishes the scanning requirements and makes the target ready for execution.

The preparation lifecycle is:

```text
       PATTERN DEFINITIONS
                |
                v
        TARGET CREATION
                |
                v
        PATTERN PREPARATION
                |
                v
        TARGET ORGANIZATION
                |
                v
            TARGET READY
```

Preparation and execution are separate stages.

This allows a target to be reused without repeatedly rebuilding its scanning configuration.

Once prepared, the target represents a stable collection of scanning requirements.

---

### 10. Scanning Lifecycle

The scanning lifecycle describes how TBS processes a prepared target.

```text
           SCANNER
              |
              v
            TARGET
              |
              v
       SCANNING REQUEST
              |
              v
       SCANNING EXECUTION
              |
              v
       MATCH IDENTIFICATION
              |
              v
       RESULT COLLECTION
              |
              v
       RESULT NOTIFICATION
              |
              v
       SCANNING COMPLETION
```

The scanning operation evaluates the patterns against their associated regions.

Whenever a match is identified, TBS associates it with its originating pattern and region.

The results are then delivered to the user.

---

### 11. Match Results

A Match represents a successful pattern occurrence within a region.

Every match identifies:

- The originating pattern.
- The associated region.
- The match position.
- The pattern's user-defined metadata.

Conceptually:

```text
MATCH
  |
  +-- PATTERN ID
  |
  +-- REGION ID
  |
  +-- OFFSET
  |
  +-- USER DATA
```

The match position is relative to the beginning of its associated region.

This provides a consistent way to identify where a signature was found.

Results are delivered through the callback interface.

The user can process matches as they are reported and decide whether scanning should continue.

---

### 12. Result Delivery

TBS uses callback-based result delivery.

This allows the application to receive matches without requiring the scanner to retain every result.

The callback represents the communication boundary between TBS and its user.

Its responsibilities include:

- Receiving identified matches.
- Processing match information.
- Accessing associated user metadata.
- Controlling whether scanning continues.

The result delivery mechanism is designed to support efficient processing of potentially large numbers of matches.

---

### 13. Resource Ownership

TBS and its users have distinct responsibilities.

| Resource | Ownership |
|---|---|
| Scanner | TBS |
| Target | TBS |
| Prepared patterns | TBS |
| Pattern metadata | User |
| Region descriptors | TBS after copying |
| Region memory | User |
| Scan callback data | User |

TBS manages its internal resources.

The user remains responsible for the lifetime of borrowed memory and metadata.

Region memory must remain valid and unchanged while a scanning operation is using it.

A target must be destroyed before its associated scanner.

---

### 14. Architectural Boundaries

TBS should maintain a clear separation between its public system model and its internal implementation.

The public architecture describes:

- Scanners.
- Targets.
- Patterns.
- Regions.
- Scanning operations.
- Matches.
- Result delivery.

The internal implementation is responsible for fulfilling those operations.

Internal implementation decisions must not unnecessarily complicate the public model.

This separation allows the engine to evolve without forcing applications to change how they interact with TBS.

---

### 15. Lifecycle and Reusability

The complete lifecycle is:

```text
        CREATE SCANNER
               |
               v
        CREATE TARGET
               |
               v
        PREPARE PATTERNS
               |
               v
          TARGET READY
               |
               v
         EXECUTE SCAN
               |
               v
         RECEIVE MATCHES
               |
               v
       SCANNING COMPLETED
               |
               v
          REUSE TARGET
               |
               v
         EXECUTE SCAN
               |
               v
         RECEIVE MATCHES
               |
               v
         DESTROY TARGET
               |
               v
        DESTROY SCANNER
```

The separation between target preparation and scanning is fundamental to target reusability.

---

### 16. Architectural Principles

TBS is built around the following principles.

**1. Pattern Identity**

Every pattern maintains its own identity throughout the scanning lifecycle.

**2. Region Independence**

Every region represents an independent search space.

**3. Explicit Associations**

Patterns explicitly define which regions they search.

**4. Unified Execution**

Multiple patterns and their associated regions are managed within a single target.

**5. Reusability**

Prepared targets can be reused across scanning operations.

**6. Clear Ownership**

Every resource has a clearly defined owner and lifetime.

**7. Separation of Concerns**

The public architecture remains independent of internal implementation decisions.

**8. Extensibility**

The system can evolve without unnecessarily changing its fundamental public model.

**9. Predictable Results**

Every match identifies its originating pattern, region, and position.

**10. Preserve the TBS Identity**

TBS remains a multi-pattern, multi-region scanning system rather than a collection of unrelated individual searches.

---

### 17. Final System Overview

```text
                THUNDER BYTE SCANNER
                          |
                          v
                       SCANNER
                          |
                          v
                        TARGET
                          |
             +------------+------------+
             |            |            |
          PATTERN 0    PATTERN 1    PATTERN 2
             |            |            |
          REGIONS      REGIONS      REGIONS
             |            |            |
             +------------+------------+
                          |
                          v
                   SCANNING OPERATION
                          |
                          v
                    MATCH IDENTIFICATION
                          |
                          v
                    RESULT COLLECTION
                          |
                          v
                    CALLBACK DELIVERY
                          |
                          v
                     APPLICATION
```

---

### 18. Project Definition

Thunder Byte Scanner is a high-performance multi-pattern memory scanning system.

It provides a unified architecture for defining binary signatures, associating them with independent memory regions, preparing reusable scanning targets, executing scanning operations, and delivering identified matches.

Its fundamental design separates the logical organization of scanning requirements from their execution.

Patterns retain their identities, regions remain independent, and targets provide a reusable representation of the complete scanning configuration.

This architecture establishes a stable foundation upon which different execution strategies and performance capabilities can evolve.

## The essence of TBS

> One scanner. Multiple targets. Multiple patterns. Independent regions. Unified execution.

**Thunder Byte Scanner — Multi-pattern scanning, organized around identity.**