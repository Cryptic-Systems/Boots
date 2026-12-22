# Military and Field-Device Research for Boots

**Snapshot:** 2026-12-22. This is a public-source design survey, not a procurement recommendation or a claim that any device is approved for a particular force.

## What military wearable systems look like

Publicly documented soldier systems combine several separate classes: body-worn compute/handheld devices, hearing-protection headsets, sensor nodes, batteries/power distribution, cables, mounts and enclosures. Boots should represent these as independent adapters rather than binding the product to one vendor ecosystem.

### Body-worn compute

The U.S. Army's public Nett Warrior overview describes a commercial end-user device, chest mount and power/data cabling as part of a dismounted soldier system. For Boots, the relevant lesson is the wearable computer's mounting, power and peripheral integration—not its tactical command-and-control role.

Commercial rugged examples worth understanding (not immediate purchase recommendations):
- Getac ZX10: rugged Android tablet; manufacturer lists IP66 and MIL-STD-810H-related environmental/drop claims.
- Getac ZX80: compact rugged Android tablet; manufacturer lists IP67 and MIL-STD-810H-related claims.
- Getac UX10/F110: Windows rugged tablet examples with environmental protection and glove/rain touchscreen claims.

Check the exact model/configuration and test report. MIL-STD-810H is a collection of tailored environmental test methods; a marketing statement does not prove testing against every method or Boots' actual exposure profile. IP ratings address ingress, not shock, temperature, battery safety or complete-system qualification.

### Hearing protection and communications headsets

3M PELTOR ComTac VI/VIII public product information describes level-dependent environmental listening, hearing protection, speech microphones and selected wired radio interfaces. This illustrates separate audio paths for ambient listening, wearer speech, communications and protected listening. Do not assume a programmable DSP API exists, and do not equate a product's advertised attenuation with a guarantee that software-controlled output is safe.

Boots should later define a vendor-neutral audio-device interface. Early tests can use computer audio interfaces and safe recorded material. A PC or phone test cannot establish protection against impulse noise; that requires qualified acoustic measurements and appropriate certified hardware.

### Wearable sensors

U.S. Army research material describes wearable physiological monitoring experiments. MIT Lincoln Laboratory documents a chest-worn sensor hub measuring heart rate, skin temperature and movement for heat-strain research. These examples demonstrate the split between small sensor nodes and a phone/computer used for display or aggregation.

Physiological signals are sensitive data and consumer readings are not medical truth. The first Boots sensor contract therefore focuses on non-diagnostic motion/activity, ambient temperature/humidity, water-contact and sensor-health observations. No medical diagnosis or autonomous medical decision is in scope.

### Power and physical integration

The U.S. Army Conformal Wearable Battery and Small Unit Power portfolio demonstrate the importance of body-worn power and interoperable charging. Boots must treat battery state, power loss, connector integrity, charging, cable strain and thermal behavior as first-class device-health concerns. Do not select a battery or connector from a web page alone.

## Field constraints to design for

- motion artifacts, shock, temperature variation, moisture and changing sensor mounting;
- dust, water ingress, condensation, vibration and drops;
- sensor drift, saturation, disconnection, clock errors and contradictory readings;
- glove use, sunlight readability, cable snagging, comfort and wearability;
- battery depletion, restart, hot-swap behavior, offline operation and thermal limits.

These are evaluation requirements, not claims that the current prototype passes them.

## Practical test path

**Stage A — computer:** build the C++ core, run deterministic tests, inject synthetic observations with controlled timestamps/confidence/failures, run long-duration CPU and memory tests, and simulate disconnected peers without operational radio transmission.

**Stage B — ordinary phone:** use it as a development sensor source and diagnostic host. Start with accelerometer/gyroscope and battery/device-temperature APIs where available. Phone placement is not calibrated body-worn placement; treat all readings as uncertain.

**Stage C — rugged/dedicated hardware:** once interfaces and power budgets stabilize, select a representative Android or Windows device, verify exact model, OS support, sensor access, connectors and security lifecycle, then add a narrow platform adapter. Test headset integration separately.

## Sources

- U.S. Army, Nett Warrior: https://cpeground.army.mil/Equipment/Equipment-Portfolio/PM-SWAR-Portfolio/Nett-Warrior/
- 3M PELTOR ComTac VIII: https://www.3m.com/3M/en_US/p/d/b5005502016/
- 3M PELTOR ComTac VI: https://www.3m.com/3M/en_US/p/d/b5005083000/
- U.S. Army Batteries, Conformal Wearable Battery: https://battery.army.mil/warfighter-hub/conformal-wearable-battery/
- U.S. Army Small Unit Power: https://cpeground.army.mil/Equipment/Equipment-Portfolio/PM-SWAR-Portfolio/Power/
- U.S. Army SBIR, wearable physiological monitoring: https://armysbir.army.mil/topics/wearable-technologies-physiological-monitoring/
- MIT Lincoln Laboratory, Physiological Status Monitoring: https://www.ll.mit.edu/r-d/projects/physiological-status-monitoring
- U.S. Army, soldier-worn sensor engineering discussion: https://www.army.mil/article/291357/industry_insight_enabling_the_future_warfighter_through_sensors_power_and_autonomy_at_the_tactical_edge
- Getac ZX10: https://www.getac.com/us/products/tablets/zx10/
- Getac ZX80: https://www.getac.com/us/products/tablets/zx80/
- Getac UX10: https://www.getac.com/us/products/tablets/ux10/

## Conclusion

Keep Boots hardware-agnostic. Begin with a C++ observation contract, deterministic local state snapshots, desktop simulation and a phone sensor adapter later. Keep headset DSP, physiological monitoring, radio integration and environmental qualification behind separate review gates.
