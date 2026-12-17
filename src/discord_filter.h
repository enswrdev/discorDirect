#ifndef DISCORD_FILTER_H
#define DISCORD_FILTER_H

/* Network filters to exclude local networks from processing */
#define DIVERT_NO_LOCALNETSv4_DST "(" \
                   "(ip.DstAddr < 127.0.0.1 or ip.DstAddr > 127.255.255.255) and " \
                   "(ip.DstAddr < 10.0.0.0 or ip.DstAddr > 10.255.255.255) and " \
                   "(ip.DstAddr < 192.168.0.0 or ip.DstAddr > 192.168.255.255) and " \
                   "(ip.DstAddr < 172.16.0.0 or ip.DstAddr > 172.31.255.255) and " \
                   "(ip.DstAddr < 169.254.0.0 or ip.DstAddr > 169.254.255.255)" \
                   ")"
#define DIVERT_NO_LOCALNETSv4_SRC "(" \
                   "(ip.SrcAddr < 127.0.0.1 or ip.SrcAddr > 127.255.255.255) and " \
                   "(ip.SrcAddr < 10.0.0.0 or ip.SrcAddr > 10.255.255.255) and " \
                   "(ip.SrcAddr < 192.168.0.0 or ip.SrcAddr > 192.168.255.255) and " \
                   "(ip.SrcAddr < 172.16.0.0 or ip.SrcAddr > 172.31.255.255) and " \
                   "(ip.SrcAddr < 169.254.0.0 or ip.SrcAddr > 169.254.255.255)" \
                   ")"

/* IPv6 filters for local networks */
#define DIVERT_NO_LOCALNETSv6_DST "(" \
                   "(ipv6.DstAddr > ::1) and " \
                   "(ipv6.DstAddr < 2001::0 or ipv6.DstAddr > 2001:1::0) and " \
                   "(ipv6.DstAddr < fc00::0 or ipv6.DstAddr > fe00::0) and " \
                   "(ipv6.DstAddr < fe80::0 or ipv6.DstAddr > fec0::0) and " \
                   "(ipv6.DstAddr < ff00::0 or ipv6.DstAddr > ffff::0)" \
                   ")"
#define DIVERT_NO_LOCALNETSv6_SRC "(" \
                   "(ipv6.SrcAddr > ::1) and " \
                   "(ipv6.SrcAddr < 2001::0 or ipv6.SrcAddr > 2001:1::0) and " \
                   "(ipv6.SrcAddr < fc00::0 or ipv6.SrcAddr > fe00::0) and " \
                   "(ipv6.SrcAddr < fe80::0 or ipv6.SrcAddr > fec0::0) and " \
                   "(ipv6.SrcAddr < ff00::0 or ipv6.SrcAddr > ffff::0)" \
                   ")"

/*
 * DiscordDirect WinDivert filter.
 *
 * Captures ONLY outbound TCP handshake/request packets on ports 443 and 80:
 *   - port 443: packets that begin with a TLS handshake record (0x16 0x03)
 *   - port 80:  packets that begin with an HTTP request method
 *
 * Inbound packets and all other traffic (UDP/QUIC, large data packets, other
 * ports) are never intercepted. Captured packets are passed through unchanged
 * unless their TLS SNI / HTTP Host matches the Discord hostlist.
 */
#define FILTER_DISCORD_DIRECT \
        "(outbound and !impostor and !loopback and tcp and " \
        "(" \
         "(tcp.DstPort == 443 and tcp.PayloadLength >= 2 and " \
          "tcp.Payload[0] == 0x16 and tcp.Payload[1] == 0x03) or " \
         "(tcp.DstPort == 80 and tcp.PayloadLength >= 4 and (" \
          "tcp.Payload32[0] == 0x47455420 or " /* GET     */ \
          "tcp.Payload32[0] == 0x48454144 or " /* HEAD    */ \
          "tcp.Payload32[0] == 0x504F5354 or " /* POST    */ \
          "tcp.Payload32[0] == 0x50555420 or " /* PUT     */ \
          "tcp.Payload32[0] == 0x44454C45 or " /* DELETE  */ \
          "tcp.Payload32[0] == 0x434F4E4E or " /* CONNECT */ \
          "tcp.Payload32[0] == 0x4F505449"    /* OPTIONS */ \
         "))" \
        ") and (" DIVERT_NO_LOCALNETSv4_DST " or " DIVERT_NO_LOCALNETSv6_DST "))"

/*
 * Russia profile filters.
 *
 * In addition to the Discord TLS/HTTP filter, outbound UDP/53 DNS queries and
 * replies from Yandex DNS on port 1253 are captured. The main loop redirects
 * only queries whose QNAME matches the Discord hostlist and passes every other
 * DNS packet through unchanged.
 */
#define FILTER_RUSSIA_DNS_QUERY \
        "(outbound and !impostor and !loopback and udp and " \
        "udp.DstPort == 53 and udp.PayloadLength >= 12)"
#define FILTER_RUSSIA_DNS_REPLY \
        "(inbound and !impostor and !loopback and udp and udp.SrcPort == 1253 and " \
        "((ip and ip.SrcAddr == 77.88.8.8) or " \
        "(ipv6 and ipv6.SrcAddr == 2a02:6b8::feed:0ff)))"
#define FILTER_DISCORD_RUSSIA \
        "(" FILTER_DISCORD_DIRECT ") or (" FILTER_RUSSIA_DNS_QUERY ") or (" \
        FILTER_RUSSIA_DNS_REPLY ")"

#endif
