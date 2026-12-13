// apictim.h
// APIC timer support.
// Created by Fred Nora.

#ifndef __SMP_APICTIM_H
#define __SMP_APICTIM_H    1

void apic_timer_setup_periodic(unsigned int vector, int masked, int lapic_info_id);

void apic_timer_set_initial_count(int value, int lapic_info_id);

void apic_timer_unmask(int lapic_info_id);
void apic_timer_mask(int lapic_info_id);

int apictim_initialize(int lapic_info_id);


#endif   


