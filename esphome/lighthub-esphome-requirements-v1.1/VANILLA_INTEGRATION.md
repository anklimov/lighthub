# Vanilla integration gate
Use unchanged LightHub firmware, record revision/hardware and baseline CAN captures. Verify lookupMAC, status request/response, item command, multi-node, config transfer, RTR where used. Compare ID/DLC/bytes/timing; no unexpected floods or duplicate execution. If vanilla lacks radio, mark radio interop N/A and test Agent A with dedicated peer. Actual LightHub radio interop only after Agent B. Exit: evidence for all required CAN checks and approved frozen contract.


v1.1: verify MAC+CRC reply and config client identity against deployed firmware; confirm status source subscription, repeated identical commands, CAN RTR capability and unchanged traffic. No fake availability or assumed radio support.
