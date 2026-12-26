// Downloads Apple's recovery payloads for both nano 7 variants without needing a device.
package main

import (
	"crypto/sha256"
	"fmt"
	"os"

	"github.com/freemyipod/wInd3x/pkg/app"
	"github.com/freemyipod/wInd3x/pkg/cache"
	"github.com/freemyipod/wInd3x/pkg/devices"
)

func main() {
	bad := false
	for _, k := range []devices.Kind{devices.Nano7, devices.Nano7Late} {
		d := k.Description()
		for _, p := range []cache.PayloadKind{cache.PayloadKindWTFUpstream, cache.PayloadKindRecoveryUpstream} {
			if k == devices.Nano7Late && p == cache.PayloadKindWTFUpstream {
				continue // shared DFU ID, same file
			}
			b, err := cache.Get(&app.App{Desc: &d}, p)
			if err != nil {
				fmt.Println(k, p, "ERROR", err)
				bad = true
				continue
			}
			fmt.Printf("%v %v %d bytes magic %q sha256 %x\n", k, p, len(b), b[:8], sha256.Sum256(b))
		}
	}
	if bad {
		os.Exit(1)
	}
}
