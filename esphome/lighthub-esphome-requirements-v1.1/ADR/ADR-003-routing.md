# ADR-003: routing
Status: Accepted

Decision: Explicit bidirectional routing, one gateway, no mesh; ingress exclusion, dedup, hop guard, bounded queues.

Consequences: implementation and tests must follow this decision; deviations require owner approval.


v1.1 correction: see ADR-006; deviceId is not always destination. Duplicate suppression limited to proven retransmissions/echo, not content equality.
